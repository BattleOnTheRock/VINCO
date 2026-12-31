#!/usr/bin/env python3
"""Static source contract checks for VINCO page/hit-region wiring."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
menu_raw = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
# The performance log (2026-12-19) wraps calls as VH_PERF_CALL("name", call()); the older checks read the plain calls.
_perf_rx = re.compile(r'VH_PERF_CALL\("[^"]*", (.*?)\);(?=\s*(?://[^\n]*)?\n)')
def unwrap_perf(text):
    return _perf_rx.sub(lambda m: m.group(1) + ";", text).replace("    vhperf::tickBegin();\n", "").replace("        vhperf::tickEnd();\n", "")
menu = unwrap_perf(menu_raw)
# Menu redesign (2026-12-19): the new tabs live in menu/redesign_view.inc (included before draw()) and their rows in
# menu/redesign_layout.inc; the checks read them where they are included.
redesign = (ROOT / "menu" / "redesign_view.inc").read_text(encoding="utf-8")
layout = (ROOT / "menu" / "redesign_layout.inc").read_text(encoding="utf-8")
assert menu.count('#include "redesign_view.inc"') == 1
menu = menu.replace('#include "redesign_view.inc"', unwrap_perf(redesign))
# Phase 4 (catalogues): the Hangar, Props and People & animals code sits where drawLibraryPage used to be.
catalogue = (ROOT / "menu" / "catalogue_view.inc").read_text(encoding="utf-8")
assert menu.count('#include "catalogue_view.inc"') == 1
menu = menu.replace('#include "catalogue_view.inc"', unwrap_perf(catalogue))
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")

def call_end(text, at):
    """Behind the bracket that closes the call beginning at `at`; brackets in texts and characters do not count."""
    depth = 0
    for m in re.compile(r'"(?:[^"\\]|\\.)*"|(?<!\w)\'(?:[^\'\\]|\\.)\'|[()]').finditer(text, at):
        depth += (m[0] == "(") - (m[0] == ")")
        if m[0] == ")" and not depth:
            return m.end()
    return len(text)


def plain(row, text):
    """A row that everybody can use: made like this, with a help text, and not in lab(...). `row` that begins with a wrapper is only looked for."""
    if not re.match(r"(?:onOff|oneOf|buttonFor|outOfReach)\(", row):
        return row in text
    return any(text[max(0, m.start() - 4):m.start()] != "lab(" and re.match(r"\s*\.explain\(", text[call_end(text, m.start()):]) for m in re.finditer(r"(?<!\w)" + re.escape(row), text))


# Page count must match the allocated page vector and navigation references.
page_enum = re.search(r"enum \{(.*?)\};", menu, re.S)
assert page_enum, "page enum missing"
pages = [x.strip() for x in page_enum.group(1).replace("\n", " ").split(",") if x.strip()]
assert len(pages) == 84, f"expected 84 pages, got {len(pages)}"  # 80: SAVES_P (2026-12-24); 81: REPORTS_P (2026-12-25); 82: BUILDER_P (2026-12-26); 83: CRASH_FIND_P (2026-12-26); 84: SET_DESIGNS_P (2026-12-31)
assert "constexpr size_t kPageCount = 84;" in menu and "g_book.sheets.resize(kPageCount)" in menu
_platform_raw = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
_platform_inc = unwrap_perf(_platform_raw)
_platform_inc += (ROOT / "menu" / "items_weather_map.inc").read_text(encoding="utf-8")
_platform_inc += (ROOT / "menu" / "tester_tools.inc").read_text(encoding="utf-8")
_platform_inc += (ROOT / "menu" / "forward" / "L-F.game.inc").read_text(encoding="utf-8")  # what the Lua mods ask of the game
_platform_inc += (ROOT / "menu" / "lua" / "mod_switch.inc").read_text(encoding="utf-8")  # switching a Lua mod on, off or anew




# Control Center contract: the content switches by page (dashboard, function list + inspector, workspace
# preview); catalogs and tools open as a workspace window; live status sits on the dashboard and in the header.
assert "drawMainDashboard(" in menu
assert "drawLibraryPage(" in menu
assert "drawWeaponLibrary(" in menu
assert "drawGenericPage(" in menu
assert "vhui::drawInspector(vhui::inspectorPanel()" in menu
assert "if (workspace) drawWorkspace(activePage);" in menu and "if (g_hubOpen) drawWorkspaceHubScreen();" in menu
assert "if (globalSearchShown()) drawSearchResults();" in menu
assert "activePage == MAIN" in menu
assert "activePage == WEAPON_LIBRARY_P" in menu

# Every hit kind is declared, has a dispatch case, and its visible control registers it.
hit_enum = re.search(r"enum HitKind \{(.*?)\};", menu, re.S)
assert hit_enum, "HitKind enum missing"
hits = re.findall(r"\b(HIT_[A-Z_]+)\b", hit_enum.group(1))
for hit in hits:
    assert f"case {hit}:" in menu, f"no dispatch case for {hit}"
    assert hit in menu[menu.index("void addHit("):menu.index("void draw()")], f"no draw/use reference for {hit}"

# Hub navigation: every page belongs to exactly one group, groups and page tabs are wired.
groups = re.search(r"vhhub::Groups g_groups\{(.*?)\};", menu, re.S)
assert groups, "hub group table missing"
grouped = re.findall(r"\b(MAIN|[A-Z_]+_P)\b", groups.group(1))
assert len(grouped) == len(set(grouped)) == 36, f"36 tabs, each once: {grouped}"
# Every other page is a sub-page of one tab or a storage page whose rows the tabs show (menu redesign 2026-12-19).
def _cases(fn):
    body = redesign[redesign.index(fn):]
    body = body[:body.index("\n}\n")]
    return body
_parents, _storage = _cases("int rdParentTab(int page)"), _cases("int rdStorageTab(int page)")
# Mod library (2026-12-22): one more tab, which takes the place of the two MODS tabs at run time (vhmodlib::applyTabs).
_runtime_tabs = ["MODS_LIBRARY_P", "RELEASE_TEST_P"]  # release-test: the second one goes before the release, 77 pages then
for page in pages:
    if page in grouped or page in _runtime_tabs:
        continue
    assert (f"case {page}:" in _parents) != (f"case {page}:" in _storage), f"page {page} is neither a sub-page nor storage"
for target in re.findall(r"return ([A-Z_]+_P);", _parents + _storage):
    assert target in grouped or target in _runtime_tabs, f"{target} is not a tab"
assert "drawHubChrome(activePage)" in menu and '#include "hub_ui.h"' in menu and '#include "vinco_ui.h"' in menu



assert "vhui::homeMove(g_homeFocus" in menu and "kHomeTileCount = vhui::kHomeCount" in menu

# Topic sorting: money and wanted level belong to PLAYER, the vehicle pages to GARAGE, SYSTEM only
# holds display, settings and tools; at most five page tabs per group.
group_rows = re.findall(r"\{([A-Z_, ]+)\}", groups.group(1))
assert "ME_VITALS_P, ME_MOVES_P, ME_WANTED_P, ME_LOOK_P, ME_VIEW_P" in group_rows
assert "INV_WEAPONS_P, INV_WORKSHOP_P, INV_ITEMS_P" in group_rows
assert "VEH_THIS_P, VEH_HANDLING_P, VEH_GARAGE_P, VEHICLE_HANGAR_P, VEH_WORKSHOP_P" in group_rows
assert "GO_TO_P, PLACES_P" in group_rows and "TIME_WEATHER_P, CITY_P, BUILD_P, STORY_TAB_P" in group_rows
assert "SET_MENU_P, SET_DESIGNS_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P" in group_rows and "RES_DISCOVERY_P, RES_LIBRARIES_P, RES_EXPLORER_P, RES_SIGNALS_P, RES_GAPS_P" in group_rows
assert all(len(r.split(",")) <= 5 for r in group_rows), "at most five page tabs per group"

# Labs: one master switch, OFF at start; nothing is called while it is OFF; every native the Labs
# code calls exists in this build's NativeDB; the natives with unknown arguments are not called.
import json
native_db = json.loads((ROOT / "data/natives-1794606036.json").read_text(encoding="utf-8"))["natives"]
labs = menu[menu.index("// Labs (System > Labs)"):menu.index("void tickHeld() {")]
labs_page = menu[menu.index("void setLabsEnabled(bool on) {"):menu.index("void setSignalsEnabled(bool on) {")]
build_fn = menu[menu.index("void build() {"):menu.index("// Discovery logger bridge")]
assert "bool g_labsEnabled = false;" in labs
assert "if (!g_labsEnabled) return;" in labs
# Round 9 (in game 2026-12-08): calm bystanders and map reveal are confirmed rows, they run without the master.
assert "if (g_calmBystanders) EVENT::SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME();" in labs and "g_labs.calm" not in menu
frame = labs[labs.index("void tickLabsFrame() {"):]
frame = frame[:frame.index(chr(10) + "}" + chr(10))]
assert "g_labsEnabled" not in frame and "tickMapReveal();" in frame
assert "if (item.held.lab) { item.held.locked = !on;" in labs_page and "i.held.locked = !g_labsEnabled;" in menu
assert "{SET_MENU_P, SET_DESIGNS_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P}" in menu and 'case LABS_P: return "Labs";' in menu
assert build_fn.count("lab(") >= 15, "experimental rows sit on their topic pages, marked [Lab]"
labs_calls = set(re.findall(r"\b[A-Z]+::([A-Z_0-9]+)\(", labs + labs_page))
assert labs_calls, "no Labs native calls found"
for name in labs_calls:
    assert name in native_db, f"Labs calls {name}, which is not in the NativeDB of build 1794606036"
# Natives taken from the cheat table are called by hash wrapper; each must exist in this build's NativeDB.
for h in set(re.findall(r"::(_0x[0-9A-F]{16})\(", menu)):
    assert h in native_db, f"{h} is not in the NativeDB of build 1794606036"
fow = labs[labs.index("void tickMapReveal()"):labs.index("void labsFillArmour")]
assert "kFowMap = 0x36548962u" in labs and "_0x7F9AA9034D23A7FB(cell, kFowMap)" in fow and "kFowPerFrame" in fow
assert "::SET_RELATIONSHIP_BETWEEN_GROUPS(" not in menu, "relationship arguments are not known"
# Proofs (gta6master): only "all bits" with the old mask read first and put back on OFF / Labs OFF.
# round 11: the vehicle row uses the same "all bits, old mask back" rule (2 more calls).
assert menu.count("ENTITY::SET_ENTITY_PROOFS(") == 4 and "ENTITY::SET_ENTITY_PROOFS(p, 0xFF, FALSE);" in menu
assert "ENTITY::SET_ENTITY_PROOFS(v, 0xFF, FALSE);" in menu and "g_vehProofsSaved = {true, v, ENTITY::GET_ENTITY_PROOFS(v)};" in menu
assert "g_proofsSaved.mask = ENTITY::GET_ENTITY_PROOFS(p);" in menu
# 2026-12-19: Full damage proofs left Labs (confirmed on VODKA): the row OFF puts the old mask back, Labs OFF keeps it.
assert "void proofsChanged(bool on) {" in menu and "labsRestoreProofs();\n    } else {" in menu, "row OFF restores proofs"
# Reserve ammo is a confirmed row now (round 9): its own OFF puts the game flag back, the Labs switch leaves it alone.
assert "&g_reserveAmmo, [](bool on) {" in menu and "_0xB97496400434A90C(p, on ? TRUE : FALSE)" in menu and "if (!on) reserveAmmoSet(false);" in menu  # through held_on_one.h: the body you leave gets FALSE too
assert "g_reserveAmmo" not in labs_page and "g_labs.ammoReserve" not in menu

# Signal recorder: master OFF at start, tracer source opt-in, no thread/file before Recording ON,
# the file is written by the recorder's worker only, the tracer reaches plugins through C exports.
recorder_h = (ROOT / "menu/signal_recorder.h").read_text(encoding="utf-8")
assert '#include "signal_recorder.h"' in menu and "{SET_MENU_P, SET_DESIGNS_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P}" in menu
assert "bool g_signalsEnabled = false;" in menu and "bool g_sigNatives = false," in menu
assert menu.count("->SetEnabled(") == 1 + menu.count("g_catalogLogger->SetEnabled("), "recorder enabled only by its switch"
assert "g_signals->SetEnabled(on);" in menu[menu.index("void setSignalsEnabled(bool on)"):menu.index("void buildSignalsPage()")]
shutdown = menu[menu.index("void shutdownMenuPlugin() {"):]
assert "g_signals->Stop();" in shutdown and "delete g_signals;" in shutdown
assert "sigStopOurTrace(\"recording OFF\")" in menu and "sigStopOurTrace(\"source off\")" in menu



assert "std::ofstream" in recorder_h and "std::ofstream" not in menu[menu.index("// Signal recorder (System > Signals)"):menu.index("void tickHeld() {")]
assert "kRecorder" in recorder_h and "rotateBytes = 2u << 20" in recorder_h and "historyBytes = 4u << 20" in recorder_h


# Model naming: user names go through the logger (own file), typing is layout-aware, traits use entity
# natives only. Model-hash natives with an unverified argument width are never called.

assert "PED::IS_PED_MALE(e)" in menu and "VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(e)" in menu
for native in ("IS_THIS_MODEL_A_BOAT(", "IS_THIS_MODEL_A_TRAIN(", "GET_VEHICLE_MODEL_NUMBER_OF_SEATS(", "GET_MODEL_DIMENSIONS("):
    assert "::" + native not in menu, f"{native} must not be called before its argument width is verified"
logger_cpp = (ROOT / "menu/catalog_logger.cpp").read_text(encoding="utf-8")
assert "VINCO_UserNames.tsv" in logger_cpp and "VINCO_ModelTraits.tsv" in logger_cpp
assert logger_cpp.count('"VINCO_ModelNames.tsv"') == 1, "the dictionary is only ever read"
assert "std::ofstream" not in logger_cpp[logger_cpp.index("bool CatalogLogger::ParseNameFile"):logger_cpp.index("void CatalogLogger::LoadUserData")]

# Thumbnail atlas: only an index and a page cache; previews come from files, never generated in the menu.
thumbs = (ROOT / "menu/thumb_atlas.h").read_text(encoding="utf-8")
assert "class AtlasIndex" in thumbs and "class PageCache" in thumbs and "kTilesPerPage = kCols * kRows" in thumbs
assert '#include "thumb_atlas.h"' in menu and "vinco::draw::image(texture" in menu and "NO PREVIEW" in menu
assert "g_thumbPages.BeginFrame()" in menu and menu.count("g_thumbPages.ReleaseAll()") >= 3
for writer in ("CreateEncoder", "savePng", "WriteSource", "ofstream"):
    assert writer not in thumbs, f"atlas code must not write images ({writer})"


# The menu asks for the pointer and keeps the mouse from the game.
for symbol in ("overlaySetMouseMode", "overlayMousePosition", "overlayTakeMouseWheel"):
    assert symbol in menu, f"missing overlay mouse API {symbol}"
assert "VH_BLOCK_MOUSE" in menu  # what the hook does with it: tests/inputhooktest.cpp, tests/windowtest.cpp, tests/wholetest.cpp

# Keyboard and mouse only: F4 toggles the menu, no pad button is a menu key, and the game's
# mouse look stays frozen while it is open and is put back without a jump when it closes.
key_map = menu[menu.index("Act keyOfPrimary(DWORD vk)"):menu.index("// \"Identify model\" dialog")]

assert 'TC(v.openKey.c_str(), f4 - 10 - keyW / 2, cy - 13, 26, 12.5f, kMint, 1);' in (ROOT / "menu/vinco_ui.h").read_text(encoding="utf-8"), "footer shows F4"
# 0.8.3 (roadmap P1, better controller use): the pad is a menu key only through padKeyOf, only while the opt-in switch
# "Game pad drives the menu" is ON (OFF by default); keyOfPrimary stays keyboard only.
assert "VK_GAMEPAD" not in key_map and "padButtonsRaw" not in menu, "keyOfPrimary must not map pad buttons"


# 2026-12-22: which buttons are held is kept apart (pad_state.inc), so a pad's brake ends cruise control and auto-drive
_held = (ROOT / "menu" / "pad_state.inc").read_text(encoding="utf-8")



main_loop = menu[menu.index("        handleInput();\n        tickHeld();"):]
main_loop = main_loop[:main_loop.index("WAIT(0);")]
mini = (ROOT / "menu" / "mini_bar.inc").read_text(encoding="utf-8")
assert "blockInputForMenu();" in main_loop
assert "if (!miniPlayThrough() || g_miniSwitchHold) return blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE);" in mini
assert "g_holdBlockAfterClose" in main_loop and "closingInputHeld()" in main_loop, \
    "keys/buttons held while closing must not reach the game"
generic = menu[menu.index("void genericListInput(int activePage) {"):menu.index("// ---- Arrange widgets (2026-12-19)")]
assert "overlayTakeMouseWheel()" in generic, "generic pages scroll with the wheel"
# Scroll bars are clickable and draggable (click jumps, held button follows the mouse, release ends the drag): inputlayerstest and
# input_walk_test ask that.
assert "vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_PAGE);" in menu
assert "vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_SEARCH);" in menu
assert "g_scrollDrag = {};" + chr(10) + "    overlaySetMouseMode(open && !(g_panelStyle == 1 && g_miniPlay));" in menu, "drag ends when the menu opens or closes"





# Settings page: save / persistent unlock / reset (round vidata)
assert "void tickRestoreSettings()" in menu and "tickRestoreSettings();" in main_loop, "saved settings restored from the main loop"
assert "L\"VINCO_Unlock.ini\"" in menu and "loadUnlockAtStart();" in menu
assert "item.onOff.at == &g_unlockPersist || item.onOff.at == &g_labsEnabled" in menu, "unlock and Labs master are not saved rows"
assert "!item.held.reach.empty() || (item.held.locked && !item.held.lab)" in menu, "risky rows are never saved or restored"
assert '"Reset every switch and choice to its start value?", true' in menu, "reset asks first"
# Indirect lists: cell 0 is not a verified count, so a clamp there is not counted as an error.
assert "g_decode.countClamped = false;" in menu and "head=0x%llX" in menu
assert "0x080D16FF" in menu, "main menu backing must be opaque"
hub_h = (ROOT / "menu/hub_ui.h").read_text(encoding="utf-8")
# Nearby natives: an address in cell 0 is copied (VirtualQuery + ReadProcessMemory), never dereferenced.
scan = menu[menu.index("std::size_t copyGameMemory("):menu.index("void resetScanFields(")]


assert "sizeof(g_indirectCells)" in scan and "ENTITY::DOES_ENTITY_EXIST(e)" in scan
assert "vhdiscovery::isIndirectResult(stats)" in menu and "vhdiscovery::isIndirectResult(o.stats)" in menu
assert "constexpr std::size_t kIndirectMaxBytes = 0x228;" in (ROOT / "menu/nearby_entity_buffer.h").read_text(encoding="utf-8")

# Wallet cash: the cheat table's inventory method, only after build, code-byte and ped-pool checks,
# calls under SEH; SET_PED_MONEY stays as a separate, honestly labelled row.
cash = menu[menu.index("g_book.sheets[CASH_P] = {"):menu.index("g_book.sheets[SETTINGS_P] = {")]
assert "const int kCashAmounts[] = {1000, 2500, 5000, 10000, 20000};" in menu
# The wallet is one $20,000 box; its limits and the order of all checks are shown by ledgertest, which runs the code.
assert "vinco::ledger::wallet(kCashAmounts[" in cash and "PED::SET_PED_MONEY(player, requested);" in cash
# SET_PED_MONEY's field holds 16 bits (in game $100,000 read back as $34,464): the row clamps to it.

assert "max $65,535" in cash
w_h = (ROOT / "menu/wallet_inventory.h").read_text(encoding="utf-8")
assert "kCurrencyCash = 0x7C407083u" in w_h and "kMaxAmount = 10000000" in w_h



# Discovery must gate OFF before the nearby natives and cap each buffer.
scanner = menu[menu.index("void scanDiscovery(bool force)") : menu.index("// Layout probe:")]
gate = scanner.index("!g_catalogLogger->IsEnabled()")
assert gate < scanner.index("scanNearby(true, ctx)")
assert gate < scanner.index("scanNearby(false, ctx)")
assert "kNearbyCapacity = 48" in menu
assert "aimedAt()" in scanner
assert "IS_ENTITY_AN_OBJECT" in menu
# The player is never observed as an NPC, and players are blocked as candidate models.
assert 'observeOnce("ped", player)' not in menu
assert "MarkPlayerModel(g_lastPlayerModel)" in scanner
# Nearby buffer sits between guard pages; native faults are visible to the menu.
assert "PAGE_NOACCESS" in menu and "nativeLastFault()" in menu

# Scans never write libraries directly: new models go to candidates, imports are user actions.
assert "g_catalogLogger->Observe(" not in menu
assert "ObserveExisting(" in menu and "ImportRecord(" in menu
# No file I/O on the game fiber for discovery diagnostics: they go through the worker queue.
assert "QueueDiagnostic(" in menu and "vhLog(\"Discovery scan" not in menu

# The weapon library: our list and what the running game has besides (tests/weaponcatalogtest.cpp); the single-grant limitation is explicit.
assert "for (const auto& w : vinco::arms::kWeapons)" in menu and "vinco::goods::weapons()" in menu

# Sets, "Give every weapon", saved outfits and Inspect ask for the shelf or the mark of a weapon, never for the words of its heading; the
# workshop asks for the place of a list, never for the words of its title. The order of the tiles' names is that of carparts::Tile.
for _name in ("platform_pages.inc", "extra_rows.inc", "inspect_studio.inc", "menu.cpp"):
    _text = (ROOT / "menu" / _name).read_text(encoding="utf-8")
    assert not re.search(r'(?:titleOf|kShelfTitles)[^\n]*==|== *(?:vinco::)?(?:arms::)?(?:titleOf|kShelfTitles)', _text), _name
_studio = (ROOT / "menu/vehicle_studio.inc").read_text(encoding="utf-8")
assert "carparts::tileOf(c.place)" in _studio and "groupOfLabel" not in _studio
assert 'kGroupName[kGroups] = {"Paint & wraps", "Wheels", "Body", "Lights & glass", "Interior", "Performance", "Extras"}' in _studio
assert "enum class Tile : int8_t { none = -1, paint, wheels, body, lights, interior, performance, extras };" in (ROOT / "menu/game/carparts.h").read_text(encoding="utf-8")

assert "EQUIP IF OWNED" in menu
# Single grant: only the game's own give (giveLibraryWeapon); the old way through the inventory request is gone.
assert "void giveLibraryWeapon(int weaponIndex)" in menu and "sehWeaponSubmit" not in menu and "g_weaponGive" not in menu
assert "give.clickable = g_labsEnabled;" in menu and "HIT_WEAPON_GIVE, 0, true};" in menu
assert "if (b.clickable) hit(onHit, r, b.kind, b.arg);" in (ROOT / "menu/vinco_ui.h").read_text(encoding="utf-8")
wallet_h = (ROOT / "menu/wallet_inventory.h").read_text(encoding="utf-8")
assert "kRvaWeaponSubmit = 0x02EE4C60" in wallet_h and "kRvaInvBalance = 0x00B1EF00" in wallet_h

# Click on a generic option row only selects it; only the control itself acts.
assert "wholeRowActs ? controlKind : rowKind, arg);" in menu
assert "HIT_OPTION_SELECT, HIT_OPTION, i);" in menu and "HIT_SEARCH_ROW, HIT_SEARCH_OPTION, index," in menu

# Explorer: game tables are copied (readGame), never dereferenced; weather list bounded.
ex = menu[menu.index("std::string readGameWeatherList() {"):menu.index("void applyGameWeather() {")]
assert "count > 512" in ex and "row(table + i * kWeatherStride, record, sizeof(record))" in ex and "plausiblePointer(table)" in ex
assert "kLoadoutDescriptions" in menu

# CTest includes both portable logger and nearby-buffer coverage.





print("ui_contract_test PASS: pages, routing, hit regions, scanner gates, player separation, guarded buffer, candidate-only scans and weapon library, hub groups, model naming, thumbnail index")

# Story status (cheat table + gta6master): reading is passive and only on Refresh; setting is [Lab],
# one-time, read back; the criminal setter restores the old score when the tier is not reached.
story = menu[menu.index("const char* kRelationshipTiers[]"):menu.index("void applyGameWeather() {")]
assert "constexpr int kCriminalGameTier[] = {2, 4, 5, 7};" in story and "kTemperamentNotFound = 6" in story
# Round 9: the setters are confirmed in game, so they are normal rows behind the confirm dialog (no Labs gate).
assert 'Story: turn on System > Labs first' not in story

for row in ('confirmed(buttonFor("Set relationship once"', 'confirmed(buttonFor("Set Jason criminal status once"',
            'confirmed(buttonFor("Set Lucia criminal status once"'):
    assert row in story, row
# Round 20: the setters are confirmed in game (2026-12-08), so a Hold row may exist - only as a risky Lab row that
# keeps the old score and condition and writes them back when it goes OFF.
assert 'risky(onOff("Hold both criminal statuses at the targets", &g_crimHold' in story, "round 23: out of Labs"
tick_story = story[story.index("void tickStory() {"):story.index("void buildStoryPage() {")]
assert "g_story.pendingRel < 0" in tick_story, "tickStory does nothing unless a set is pending"
print("story checks PASS")

# Snow was removed 2026-12-20 (the game draws hail, not snow): no snow rows, no write into the game's data left.
assert "applySnowPreset" not in menu and "kRvaSnowOverride" not in menu and "trySnowCandidate" not in menu
assert "WriteProcessMemory(" not in menu and "writeGameFloat(" not in menu  # a plain, checked copy does it: menu/game_write.h
print("snow removal checks PASS")

# Cheat table re-check: CE assembler numbers are hex (mov ecx,131 = 305 columns, 305 x 305 = 0x16B59 cells).
assert "kFowCells = 0x16B59, kFowColumns = 0x131," in menu
# Extra [Lab] rows from the table: re-applied only while Labs is ON, all undone on Labs OFF.
assert "moreRestoreAll();" in labs_page and "moreTick(p);" in menu
more = menu[menu.index("void moreRestoreAll() {"):menu.index("void moreTick(Ped p) {")]
for undo in ("_0xBD98CF676638B3A1(FALSE)", "_0xD41C3E867A5D4652(FALSE)",
             "moreResetWeapon()", "moreRestoreVehicle(kMoreTopSpeed | kMoreContact)"):
    assert undo in more, f"Labs OFF must undo {undo}"
# Silent footsteps and "screen effects off" left Labs (confirmed in game 2026-12-21): Labs OFF leaves them alone, and what keeps them up
# stands in front of the Labs switch (code review 2026-12-25: behind it they did nothing while Labs was off).
assert "SET_PED_CONFIG_FLAG(p, 61, TRUE)" not in more and "g_more.silentSteps = silentSteps;" in more, "Labs OFF keeps silent footsteps"
slow = menu[menu.index("void tickLabsSlow() {"):]
gate = slow.index("if (!g_labsEnabled) return;")
assert 0 <= slow.find("if (g_more.silentSteps && me().valid()) PED::SET_PED_CONFIG_FLAG(me(), 61, FALSE);") < gate, "silent footsteps: kept up without Labs"
assert 0 <= slow.find("tickNoScreenEffects();") < gate, "screen effects off: kept up without Labs"
assert 'onOff("Silent footsteps", &g_more.silentSteps' in menu and 'lab(onOff("Silent footsteps"' not in menu
# round 14: the vehicle restore puts back exactly the bits that were applied
mrv = menu[menu.index("void moreRestoreVehicle(int bits) {"):menu.index("void moreResetWeapon() {")]
assert "if (bits & kMoreTopSpeed) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(v, 0.0f);" in mrv
assert "if (bits & kMoreContact) VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(v, TRUE);" in mrv
# Round 9: Kill engine and No gravity are confirmed rows; Labs OFF keeps them, they tick without the master.
assert "g_more.killEngine = killEngine;" in more and "g_more.noGravity = noGravity;" in more
slow = menu[menu.index("void tickLabsSlow() {"):]
assert slow.index("moreTickVehicle();") < slow.index("if (!g_labsEnabled) return;")
veh = menu[menu.index("void moreTickVehicle() {"):]
veh = veh[:veh.index(chr(10) + "}" + chr(10))]
assert "g_labsEnabled && topSpeedNow() > 0" in veh and "g_labsEnabled && g_more.noContactBoom" in veh

print("ct extras checks PASS")

# Round 5: read-only balance getters with full prologue + local-ped check; waypoint fallback copies only.

assert 'confirmed(buttonFor("Register as personal vehicle"' in menu and plain('outOfReach("Radio: choose station / off")', menu)
print("round5 checks PASS")

# Round 6 / 31: bank deposit ([Lab], two presses, every check and the save copy before the game's own transaction; the
# account's number is never written directly), read-only pool inspector, spawn tracking (delete only what this menu spawned).
bank = menu[menu.index("void bankDeposit(int64_t amount) {"):]
bank = bank[:bank.index("\n}\n")]
assert bank.index("g_bankConfirm.until") < bank.index("vinco::ledger::accountIn(amount)"), "bank: two presses, then the ledger (its checks: ledgertest)"
assert "0x00B7CA60" not in menu, "no HUD message (doubled the bank in Kerosene)"
assert 'risky(confirmed(buttonFor("Deposit to bank", [] { bankDepositConfirmed(bankAmount()); })' in menu
assert 'oneOf("Bank amount", &g_bankAmountIndex, textsOf(kBankAmountNames)' in menu and "if (item.oneOf.at == &g_bankAmountIndex) return false;" in menu
own = menu[menu.index("void askBankAmount() {"):menu.index("void bankDepositConfirmed(int64_t amount) {")]
assert "bankDeposit" not in own.replace("vhbank", "") and "vinco::ledger::kAccountLimit" in own, "typing an amount pays nothing in"
dep = menu[menu.index("void bankDepositConfirmed(int64_t amount) {"):]
dep = dep[:dep.index("\n}\n")]
assert dep.index("g_bankConfirm = {amount") < dep.index("bankDeposit(amount);"), "confirm dialog = first press"
pools = menu[menu.index("std::string readEntityPools() {"):]
pools = pools[:pools.index("\n}\n")]
assert "WriteProcessMemory" not in pools and "ps.site + 7 + static_cast<int64_t>(disp) != ps.global" in pools
dele = menu[menu.index("void deleteMySpawns() {"):menu.index("void spawnCopyOfMyVehicle() {")]
assert "for (auto& s : g_spawned)" in dele and 'lab(buttonFor("Delete my spawned entities"' in menu
assert menu.count("rememberSpawn(created,") == 7, "round 24: My vehicles spawn is remembered too (2026-12-19: + the library spawn without waiting; 2026-12-20: + saved people)"
print("round6 checks PASS")

# Round 7 (Control Center redesign): opaque backdrop, confirm before save-changing rows, modal order,
# workspaces, global search, launcher keys; the GUI header stays native-free.
vui = (ROOT / "menu/vinco_ui.h").read_text(encoding="utf-8")
assert "constexpr uint32_t kBack = 0x05080CFF;" in vui and "R(0, 0, kRefW, kRefH, kBack);" in vui, "opaque backdrop"
for forbidden in ("natives.h", "ReadProcessMemory", "WriteProcessMemory", "VirtualQuery", "::GET_", "::SET_"):
    assert forbidden not in vui, f"vinco_ui.h must stay native-free ({forbidden})"
act = menu[menu.index("void activateOption(int pageIndex, int itemIndex, int direction = 0, bool confirmedByUser = false) {"):]
act = act[:act.index("\n}\n")]
assert act.index("if (item.held.locked) return;") < act.index("if (!confirmedByUser && !item.held.question.empty())") < act.index("if (item.opens >= 0)")
assert "g_confirm = {true, pageIndex, itemIndex, direction, 0};" in act, "CANCEL has the focus"
for row in ('confirmed(buttonFor("Deposit to bank"',
            'confirmed(lab(buttonFor("Delete my spawned entities"', 'confirmed(buttonFor("Register as personal vehicle"',
            'confirmed(buttonFor("Reveal the whole map"', 'confirmed(buttonFor("Set relationship once"',
            'confirmed(buttonFor("Set Jason criminal status once"',
            'confirmed(buttonFor("Set Lucia criminal status once"',
            'confirmed(buttonFor("Add cash to wallet (game inventory)"'):
    assert row in menu, f"save-changing row without confirm: {row}"
# Who gets a key, and what ESC takes away first: inputlayerstest (the order) and input_walk_test (the real menu).

assert "if (!isWorkspacePage(page)) g_workspaceOpen = false;" in menu
assert "std::lock_guard<std::mutex> lock(g_globalSearchLock);" in menu

print("round7 redesign checks PASS")

# Vehicle finder: the Hangar shows only accepted vehicles; its finder opens the Discovery Center on the validated
# vehicle candidates or accepts them all (user action only, never automatic). Model Database links to the Hangar.
assert "HIT_SCROLLBAR, HIT_VEHICLE_FINDER, HIT_VEHICLE_CLASS, HIT_PROP_IMPORT, HIT_PROP_CATEGORY,\n               HIT_CLOTH_CARD, HIT_CLOTH_CATEGORY, HIT_CLOTH_SEARCH, HIT_CLOTH_ACTION,\n               HIT_CLOTH_ADD, HIT_MINI_TAB, HIT_MINI_ROW, HIT_MINI_FULL, HIT_MINI_CLOSE, HIT_MINI_SWITCH,\n               HIT_PART, HIT_ACTIVE_CHIP, HIT_LIVE, HIT_PIN, HIT_CAT_FAMILY, HIT_CAT_CHIP, HIT_CAT_SORT, HIT_CAT_FOLD,\n               HIT_GARAGE_CARD, HIT_GARAGE_ACT, HIT_GARAGE_PICK, HIT_GARAGE_SPOT,\n               HIT_STUDIO, HIT_STUDIO_OPEN };" in menu
# Catalogues (menu redesign 2026-12-19): families on the left, class chips above the cards, sort, research fold.
assert "default: return propCategory(record.model_class);" in menu and "if (family != st.family) continue;" in menu
assert "case HIT_CAT_FAMILY:" in menu and "case HIT_CAT_CHIP:" in menu and "hitRect(r, HIT_CAT_CHIP, static_cast<int>(i));" in menu
assert "if (category) return catStepFamily(page, category);" in menu and "if (filter) return catStepChip(page, filter);" in menu
finder = menu[menu.index("void openVehicleFinder() {"):]
finder = finder[:finder.index(chr(10) + "}" + chr(10))]
assert "Category::Vehicle" in finder and "g_candidateStatusFilter = 1;" in finder and "openWorkspace(CANDIDATES_P);" in finder
assert 'cats.push_back({"Vehicle finder", countText(g_statusCache.vehicleCandidatesValidated), HIT_VEHICLE_FINDER, 0, false});' in menu
assert 'cats.push_back({"Accept validated",' in menu and "acceptValidated(static_cast<int>(vhcandidates::Category::Vehicle));" in menu
assert "case 0: return VEHICLE_HANGAR_P;" in menu, "the quick switch (NUM *) starts with the Hangar"
assert "Every vehicle model the Discovery Logger has seen near you" not in menu, "the Hangar holds accepted vehicles only"
bulk = menu[menu.index("void acceptValidated(int categoryFilter) {"):menu.index("void acceptVisibleValidated() {")]
assert "c.status != vhcandidates::Status::Validated) continue;" in bulk and "importCandidate(c, true)" in bulk
assert "Observe(" not in menu.replace("ObserveExisting(", ""), "no automatic import into a library"
print("vehicle finder checks PASS")

# Round 9 (in game 2026-12-08): wheel counts every notch; confirmed rows left Labs; damage/radio diagnostics;
# Weapon Library cards and inspector show atlas tiles keyed by the 32-bit weapon hash.
assert "int wheelSteps() {" in menu and "g_wheelRemainder / WHEEL_DELTA" in menu
assert menu.count("wheelSteps()") >= 5 and "wheel < 0 ? 1 : -1" not in menu, "no list moves one row per tick any more"
vui_h = (ROOT / "menu/vinco_ui.h").read_text(encoding="utf-8")
assert "inline int wheelCursor(int cur, int steps, int shown, int count) {" in vui_h
for row in ("Calm bystanders (no shocking events)", "Infinite reserve ammo", "Kill engine (stays off)", "No gravity",
            "Clean this vehicle", "Hotwire and unlock this vehicle", "Upgrade", "Install upgrade",
            "Ground teleport distance", "Teleport forward onto the ground"):
    assert plain(f'onOff("{row}"', menu) or plain(f'buttonFor("{row}"', menu) or plain(f'oneOf("{row}"', menu), row
for row in ("Weapon damage", "Radio: skip forward"):
    assert f'lab(oneOf("{row}"' in menu or f'lab(buttonFor("{row}"' in menu, f"{row} stays a Lab row (not confirmed)"
# round 11: "Register as personal vehicle" lost its confirmation (user report: does not really work, changed since).
assert menu.count("Confirmed in game 2026-12-08.") >= 14
assert "moreLogWeaponDamage(read != FALSE, hash);" in menu and "void moreTickAimedDamage(Ped p) {" in menu

assert "AUDIO::_0xBB4785FF35F169D8(" not in menu  # round 14: weapon-component native, not radio
assert menu.count('drawAtlasTile("weapon", "native_hash32", wsHex(weapon.type),') == 2
assert 't == "weapon"' in thumbs
print("round9 checks PASS")


# Atlas complete (2026-12-08): the Discovery Center detail panel shows the candidate's atlas tile, never for a player
# model; the atlas tool builds every type the menu draws (vehicle, animal, ped, object, weapon).
cand = menu[menu.index("void drawCandidatePage(float x, float y, float w, float h) {"):menu.index("void drawWeaponLibrary() {")]
assert "drawAtlasTile(libraryType, \"spawn_key64\", vhcandidates::formatKey(c->modelKey)" in cand
assert "const bool playerModel = g_candidates.IsPlayerModel(c->modelKey);" in cand and "playerModel ||" in cand
tool = (ROOT / "tools/build_thumb_atlas.py").read_text(encoding="utf-8")
for etype in ("vehicle", "animal", "ped", "object", "weapon"):
    assert f'built["{etype}"]' in tool, etype
    assert f't == "{etype}"' in thumbs, etype
assert 'PLAYER_MODELS = re.compile(r"^(cs_jason|cs_lucia|player_.*)$")' in tool
assert "INDEX_BASE = \"https://six.mics.dev/explorer/\"" in tool and "args.fetch" in tool, "loads only on --fetch"
print("atlas complete checks PASS")

# Round 10: research round 3 follow-ups (radio diagnosis, skip forward, second damage candidate).
assert 'lab(buttonFor("Radio: skip forward", [] { moreRadioSkip(); })' in menu
assert "AUDIO::SKIP_RADIO_FORWARD();" in menu
for n in ("DOES_PLAYER_VEH_HAVE_RADIO", "GET_PLAYER_RADIO_STATION_INDEX", "IS_RADIO_RETUNING"):
    assert f"AUDIO::{n}()" in menu, n
assert "tickRadioReadback();" in menu and "g_radioReadbackAt = MISC::GET_GAME_TIMER() + 1500;" in menu
assert 'lab(oneOf("Weapon damage (alt native)", &g_more.altDamage' in menu
assert "if (i == 0) moreResetAltDamage();" in menu, "alt damage goes back to 1.0 when Off"
assert "if (g_more.altDamage) moreResetAltDamage();" in menu, "Labs OFF restores the alt damage"
assert "SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(me(), 1.0f)" in menu
assert "SET_VEH_RADIO_STATION" not in menu.replace("(SET_VEH_RADIO_STATION etc.) do not exist", ""), "no invented natives"
print("round 10 checks PASS")

# Round 10b: risk warnings and the remaining research candidates.
ui = (ROOT / "menu" / "vinco_ui.h").read_text(encoding="utf-8")
assert "MenuRow risky(MenuRow i, std::string risk, std::string question = \"\")" in menu
assert "i.held.red = true;" in menu and "WARNING - can change the rest of the game: " in menu
assert "v.risk = true;" in menu and "view.risk = item.held.reach;" in menu and "v.risk = item.held.reach;" in menu
assert "v.risk ? kRed" in ui and "Warning: can change the rest of the game" in ui and "Warning - can change the rest of the game" in ui
for row in ("Register as personal vehicle", "Reveal the whole map", "Add cash to wallet (game inventory)",
            "Deposit to bank", "Set relationship once",
            "Set Jason criminal status once", "Set Lucia criminal status once"):
    i = menu.index('"' + row + '"')
    assert "risky(" in menu[max(0, i - 60):i], row + " carries the risk warning"
# player model: 64-bit key, never through the 32-bit Hash wrapper; discovery keeps the original as player model
# round 13: 0x895CEAF912BFC7FF is not SET_PLAYER_MODEL (hexm): it must never be called
assert "vh::invoke<void>(kNativeSetPlayerModel" not in menu
assert 'risky(buttonFor("Become the person you aim at", [] { becomeAimed(); })' in menu, "round 20: model change via _CHANGE_PLAYER_TO_PED (round 23: out of Labs)"
assert "PLAYER::SET_PLAYER_MODEL(" not in menu, "the SDK wrapper would cut the 64-bit model key to 32 bits"
assert "g_lastPlayerModel = ENTITY::GET_ENTITY_MODEL(ctx.player);" in menu

# NPC melee, focus and interior
assert plain('oneOf("NPC melee damage", &g_more.aiMelee', menu)
assert "if (i == 0) PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER();" in menu
assert 'lab(buttonFor("Focus meter: read", [] { focusReadMeter(); })' in menu
fr = menu[menu.index("void focusReadMeter()"):menu.index("void interiorReadHere()")]
assert "SET_" not in fr and "VI_CHARGE" not in fr and "VI_FILL" not in fr, "focus row only reads"
assert 'lab(buttonFor("Interior here: read id", [] { interiorReadHere(); })' in menu
print("round 10b checks PASS")

# Round 10c: emotes (scenarios in place) and interior entity sets.
import re as _re
import sys
sys.path.insert(0, str(ROOT / "tools"))
from shared import joaat

emotes = _re.findall(r'\{"([^"]+)", "([a-z_]+)", 0x([0-9A-F]{8})u\}', menu[menu.index("const Emote kEmotes[]"):menu.index("constexpr int kEmoteCount")])
assert len(emotes) >= 20, "curated emote list"
for label, scen, h in emotes:
    assert joaat(scen) == int(h, 16), scen + " hash is joaat(name)"
assert "TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, e.hash, 0, TRUE, 0, -1.0f, FALSE);" in menu, "script literal values"
assert "TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);" in menu
assert 'if (myVehicle().valid()) return notify("Emote: get out of the vehicle first");' in menu
assert "PED::IS_PED_USING_SCENARIO_HASH(p, e.hash)" in menu and "tickEmoteReadback();" in menu
for row in ('oneOf("Emote", &g_emoteIndex', 'buttonFor("Play emote"', 'buttonFor("Stop emote"'):  # round 24: out of Labs
    assert plain(row, menu), row
# interior sets
assert '#include "interior_sets_data.h"' in menu
hdr = (ROOT / "menu" / "interior_sets_data.h").read_text(encoding="utf-8")

rows = _re.findall(r"\{0x([0-9A-F]{8})u, \"([^\"]*)\", \"[^\"]*\", (\d+), (\d+)\}", hdr)


assert "INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(id, reinterpret_cast<Any>(&pos), reinterpret_cast<Any>(&nameHash));" in menu
assert "alignas(16) uint64_t nameHash = 0;" in menu and "alignas(16) Vector3 pos;" in menu, "Vec3V (16 bytes) and an 8-byte cell for the uint32 name hash"
assert "INTERIOR::DEACTIVATE_INTERIOR_ENTITY_SET(now, sh, TRUE);" in menu
assert "INTERIOR::ACTIVATE_INTERIOR_ENTITY_SET(now, sh, 0, TRUE);" in menu
assert "if (now != g_intScan.id || !INTERIOR::IS_VALID_INTERIOR(now))" in menu, "toggle only in the scanned interior"
i = menu.index('"Interior set: switch on/off"')
assert "risky(" in menu[max(0, i - 60):i], "interior set switch carries the risk warning"
assert 'lab(buttonFor("Interior sets: scan here"' in menu and 'lab(oneOf("Interior set", &g_intSetIndex' in menu
gen = (ROOT / "tools" / "gen_interior_sets.py").read_text(encoding="utf-8")
assert "credited in NOTICE.md" in gen
print("round 10c checks PASS")

# Round 11: user test report 2026-12-08 21:00-21:19.
assert "g_noLeftClickGas && !keyDownRaw(VK_RBUTTON) && myVehicle().valid()" in menu, "aiming keeps drive-by fire"
assert plain('onOff("Left click does not accelerate", &g_noLeftClickGas)', menu) and "bool g_noLeftClickGas = true;" in menu
reg = menu[menu.index("void moreRegisterVehicle()"):menu.index("void moreHotwire()")]
assert "moreCleanVehicle()" not in reg and "kTrackerItems" not in reg, "register leaves the trackers alone"
assert "PLAYER::_0xB75562FC1AFDD722(player, v, TRUE);" in reg
assert "ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);" in menu and "tickSpawnChecks();" in menu
assert 'rememberSpawn(created, page == ANIMAL_LIBRARY_P ? "animal" : "ped", key);' in menu
assert "void sigEnsureNativeRecording()" in menu and menu.count("sigEnsureNativeRecording();") == 2
assert 'ImportRecord("object", "spawn_key64", key, name, "dictionary", 0, "")' in menu
assert 'buttonFor("Prop Library: add the dictionary\'s props"' in menu
print("round 11 checks PASS")
# Round 11b: unnamed candidates take the dictionary name (forced view refresh and dictionary reload).
assert "int refreshCandidateNames() {" in menu and "if (force) refreshCandidateNames();" in menu
assert menu.count("const int named = refreshCandidateNames();") == 2
print("round 11b checks PASS")

# Round 12: one log file per run in VINCO/logs with date and time; bigger limits.




assert 'runLogPath("VINCO_Signals")' in menu and 'runLogPath("VINCO_Discovery")' in menu
assert "options.rotateBytes = 32ull << 20;" in menu
assert "kDiagnosticLogLimit = 16 * 1024 * 1024" in (ROOT / "menu" / "catalog_logger.h").read_text(encoding="utf-8")
print("round 12 checks PASS")

# Round 13: spawned peds/animals were invisible; made visible right after the spawn.
assert "if (!ENTITY::IS_ENTITY_VISIBLE(e)) {" in menu and "ENTITY::SET_ENTITY_VISIBLE(e, TRUE);" in menu
print("round 13 checks PASS")

# Round 14 (2026-12-09): audit against hexm + logic review.
assert "_0xBB4785FF35F169D8(" not in menu and plain('outOfReach("Radio: choose station / off")', menu)
assert 'buttonFor("Next radio track"' not in menu  # ungated duplicate of the [Lab] skip-forward row
assert 'g_book.sheets[WEAPONS_P].rows[4]' not in menu and 'kLoadoutDescriptions[index]' in menu  # a row by its number is another one tomorrow
assert "Vehicle g_vehGodApplied, g_vehInvisApplied;" in menu



assert "void moreRestoreVehicle(int bits) {" in menu and "g_moreApplied |= want;" in menu
assert "moreRestoreVehicle(kMoreTopSpeed | kMoreContact);" in menu
assert "std::vector<AimedDamage> g_moreAimedPeds;" in menu and "g_moreAimedPeds.clear();" in menu
mra = menu[menu.index("void moreRestoreAll() {"):menu.index("void moreLogWeaponDamage(")]
assert mra.index("_0xBD98CF676638B3A1(FALSE)") < mra.index("if (p.valid()) {"), "police restore outside the ped check"
assert "first-person view they changed" not in menu and "VINCO_Discovery.log" not in menu and "VINCO_Trace.log" not in menu
assert "row->oneOf.texts.empty() ? 0 : std::clamp(g_intSetIndex" in menu
print("round 14 checks PASS")

# Round 15 (2026-12-09): Hangar sorted/filtered by the game's vehicle classes; empty Prop Library offers the import.

# menu redesign: the classes are the chips of the family; the family comes from the class group
assert "case 0: return kVehicleFamilyOfGroup[vehicleClassGroup(record.model_class)];" in menu
assert "if (page == VEHICLE_HANGAR_P) return std::to_string(vehicleClassGroup(record.model_class));" in menu
assert "std::stable_sort(indices.begin(), indices.end()," in menu
assert "case HIT_PROP_IMPORT:  // empty Prop Library: the user adds the dictionary's props (never automatic)" in menu
assert '"ADD KNOWN PROPS FROM DICTIONARY"' in menu
cl = (ROOT / "menu" / "catalog_logger.cpp").read_text(encoding="utf-8")
for tok in ("helicopter", "plane", "sportsclassic", "trailer", "train", "utility", "commercial", "industrial", "aircraft"):
    assert f'"{tok}"' in cl[cl.index("static const std::vector<std::string> vehicle{"):cl.index("static const std::vector<std::string> ped{")], tok





print("round 15 checks PASS")

# Round 16 (2026-12-09, from the 02:27 session logs): story message shows the value BEFORE the change;
# notify() writes each message once (helpers that return text for notify() use logForNotify).
ssc = menu[menu.index("void storySetCriminal(int character) {"):]
ssc = ssc[:ssc.index("\n}\n")]
assert "const int before = criminalFromGameTier(tier);" in ssc and ssc.index("const int before") < ssc.index("storyApplyCriminal(")
assert "kCriminalTiers[before]" in ssc and "g_story.criminal[character] >= 0 ? kCriminalTiers" not in ssc

assert 'logLine((std::string("VINCO: ") + b).c_str());\n    notify(b);' not in menu
assert 'logLine(("VINCO: " + text).c_str());\n    notify(text);' not in menu
for fn in ("std::string storyRefresh() {",):
    body = menu[menu.index(fn):]
    assert "logForNotify(" in body[:body.index("\n}\n")], fn
print("round 16 checks PASS")

# Round 18: workshops, panel colours, changelog, cursor after closing
theme = (ROOT / "menu/theme.h").read_text(encoding="utf-8")
hub = (ROOT / "menu/hub_ui.h").read_text(encoding="utf-8")
assert '#include "theme.h"' in hub and "vhtheme::rect(" in hub and "vhtheme::text(" in hub
assert "draw::fill(" not in menu and "draw::text(" not in menu, "every menu draw goes through the colour mode"
assert "enum Mode { DARK = 0, LIGHT = 1, HIGH_CONTRAST = 2 };" in theme
assert 'oneOf("Panel colours", &vhtheme::mode(), {"Dark", "Light colours", "High contrast"}' in menu
assert 'L"VINCO_Theme.ini"' in menu and "loadThemeAtStart();\n    captureStartValues();" in menu
assert "appendChangelogRows(g_book.sheets[SETTINGS_P].rows);" in menu and 'headline("Changelog")' in menu and 'headline("Goals")' in menu

assert "index != VEHICLE_WORKSHOP_P && index != WEAPON_WORKSHOP_P" in menu, "workshop rows are not saved settings"


assert 'risky(lab(onOff("Fit without the kit check (any part)"' in menu
assert "tickWorkshop(g_book.way.empty() ? MAIN : g_book.way.back());" in main_loop


print("round 18 checks PASS")

# Round 19 (2026-12-11): People Nearby + Bodyguards (Cookie Trainer / Kerosene template), impact effects, undo teleport.
assert '"HOME", "ME", "INVENTORY", "VEHICLE", "TRAVEL", "PEOPLE", "WORLD", "MODS", "RESEARCH", "SETTINGS"' in menu
assert "{NEARBY_P, CROWD_P, GUARDS_P, NPC_LIBRARY_P}" in menu and "{0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};" in menu
people = menu[menu.index("// ===================================================================== People and bodyguards (round 19)"):menu.index("std::string hexCells(")]
assert "void nearbyListOf(" in people and "prepareBuffer(BufferInit::Zero)" in people and "processEntity" not in people, \
    "the People scan reuses the guarded buffer but never feeds the discovery catalog"
assert "if (raw.fault) return;" in people and "if (stats.changedBeyondExpected) return;" in people
assert "e == self || e == other" in people and "PED::IS_PED_A_PLAYER(e)" in people, "never you, the other character or a player"

assert "    tickFreezeAi(self, now);  // Freeze world AI left Labs 2026-12-20" in people, "Freeze world AI out of Labs 2026-12-20"





assert "index != PEOPLE_P && index != SQUAD_P" in menu, "people pages are never saved/restored"
assert "tickPeople(g_book.way.empty() ? MAIN : g_book.way.back());" in menu and "tickImpact();" in menu
assert '"Remove the selected person from the world?", true' in people, "delete asks first"
# Code review, round 2 (2026-12-25): with "Select everyone nearby" the question says so, and Go to them goes one way only
assert 'g_peopleSelectAll ? "Remove EVERYONE in the scan radius from the world (' in people, "delete for everyone asks for everyone"
_go = people[people.index('rows.push_back(buttonFor("Go to them", [] {'):]
_go = _go[:_go.index("}).explain(")]
assert "crowd(" not in _go and _go.count("teleport(mover(),") == 1, "Go to them: one teleport, also with everyone selected"
assert "    peopleLabsOff();\n" in menu and "void peopleLabsOff() {" in people, "Labs OFF calms the riot and stops impact effects"
print("round 19 checks PASS")

# ---- Round 20 (2026-12-11): rows seen in other trainers --------------------------------------------------------
r20 = menu[menu.index("// ===================================================================== Round 20 (2026-12-11)"):menu.index("std::string hexCells(const uint64_t* cells")]
# every new row is a Lab row; the save-changing ones are risky as well
for row in ('onOff("Freecam", &g_freecam', 'onOff("Ghost observer", &g_ghost', 'oneOf("Wide field of view", &g_wideFov',
            'buttonFor("Auto-drive to the waypoint"', 'buttonFor("Auto-drive: cruise around"', 'buttonFor("Stop auto-drive"',
            'risky(buttonFor("Become the person you aim at"', 'risky(lab(buttonFor("Hulk form (Kyle\'s monster)"',
            'buttonFor("Back to my character"', 'buttonFor("Shockwave now"', 'onOff("Stomp on landing"',
            'oneOf("Body fat", &g_bodyFat', 'oneOf("Body muscle", &g_bodyMuscle', 'buttonFor("Body shape: back to own"',
            'risky(lab(buttonFor("Force mission fail"', 'onOff("Mark the selected person on the map"',
            'onOff("Mark bodyguards on the map"'):
    assert plain(row, menu), row
assert menu.count('oneOf("Shape: ') == 6
# wiring: one tick, Labs OFF puts everything back, camera states are never saved
assert "        tickImpact();\n        tickRound20();\n" in menu
assert "    peopleLabsOff();\n    round20LabsOff();\n" in menu
assert "if (item.onOff.at == &g_freecam || item.onOff.at == &g_ghost) return false;" in menu
off = r20[r20.index("void round20LabsOff() {"):]
assert "criminalHoldRelease()" not in off, "round 23: the criminal status hold is no longer a Lab row, Labs OFF keeps it"
assert "driveStop(" not in off, "auto-drive is no Lab row any more, cruising around neither: Labs OFF leaves it"
for call in ("fovRelease()", "backToStoryCharacter(true)"):
    assert call in off, "Labs OFF: " + call
# camera: verified within 0.4 s or the next type / no-clip; render off and focus cleared on exit



# auto-drive: Cookie's arguments, driver's seat only, W/S takes over




# mission fail switches the damage locks off first
fail = r20[r20.index("void forceMissionFail() {"):]
fail = fail[:fail.index("\n}\n")]
assert fail.index("setGuards({});") < fail.index("SET_ENTITY_HEALTH(p, 0")
# criminal hold keeps the old values once and gives them back: tests/guardstest.cpp


# throws never touch you, your car, the other character, players, guards or animals: tests/throwstest.cpp



# model change: never the misnamed 0x895CEAF912BFC7FF; the way itself and the body shape: tests/bodytest.cpp
_body = (ROOT / "menu" / "features" / "body.cpp").read_text(encoding="utf-8")
assert "0x0AB768C90340657Cull" in _body and "0x895CEAF912BFC7FF" not in _body + r20
assert "kKyleMonsterKey = 0x4C602B0FD4B9212Bull" in menu
assert "tickBodyChange();  // also with Labs OFF" in r20
assert "KLVS and Z-ROX" in menu, "credits for the body-shape method"
# blips: removed by pointer cell, pinned with the scripts' hash

print("round 20 checks PASS")

# ---- Round 20 review: section headings, unblocked freecam keys, dashboard -------------------------------------

assert "if (it.read.heading) return 0;" in menu and "if (item.read.heading) return;  // a heading has no hit region" in menu

assert "if (it.read.heading || rdMissing(it)) continue;" in menu and "if (leaf.read.heading) return;" in menu, "search never lists a heading"


for title in ("Health and protection", "Movement and powers", "Characters", "Emotes", "Body shape", "Camera", "Auto-drive",
              "Fuel and nitrous", "Wanted level", "Places", "Interiors", "Saved settings", "Changelog", "Goals"):
    assert 'headline("%s")' % title in menu, title
assert '{"PN", "People Nearby", "People", PEOPLE_P}' in menu and '{"W", "World & Traffic"' not in menu, "no duplicate W badge"
assert plain('onOff("Keep the tank full (refill)", &g_labs.fuel)', menu), "two rows were both called Infinite fuel"
ui = open(ROOT / "menu" / "vinco_ui.h", encoding="utf-8").read()
assert "if (v.header) {  // section heading" in ui
print("round 20 review checks PASS")

# ---- round 21: modern panel (soft corners, active row, row spacing, inspector chips, key hints, US spelling)
import re as _re
hub = (ROOT / "menu/hub_ui.h").read_text(encoding="utf-8")
assert "inline void softR(" in hub and "inline void softFrame(" in hub and "inline int cornerInsets(" in hub
assert "kRowPitch = 64.f" in ui, "8 px between list rows"
assert "softR(r, v.selected ? kSelected : kCardAlt, kRadControl);" in ui, "rows have soft corners"
assert "softR({r.x, r.y + 10, 4, r.h - 20}, kMint, 2);" in ui, "active row accent bar"
assert "inline float inspectorChips(" in ui and '"RISKY"' in ui, "inspector status chips"
# Key hints: one style (" \xB7 " between hints, keys in capitals).
for s in _re.findall(r'"((?:[^"\\]|\\.)*)"', menu + ui):
    if _re.search(r"\b(NUM|ESC|ENTER)\b", s):
        assert "  |  " not in s, f"key hint with '|': {s}"
        assert not _re.search(r"\b(Enter|Esc) (keep|restore|clear|cancel)", s), f"key in lower case: {s}"
# UK spelling in everything the menu shows (2026-12-13, decided: UK English; native names in capitals are left
# as the database spells them, place and licence names as they are: "MIT License").
uk = _re.compile(r"(?<![\w./\\-])(colors?|Colors?|catalogs?|Catalogs?|armor|Armor|behavior|neighbor|tires|jewelry|[Cc]enter|recognized|km/h)(?![\w.])")



# Saved settings of renamed rows still load.


print("round 21 checks PASS")

# ---- round 22: Freeze world AI (people and their cars around you, released on OFF and Labs OFF)
fz = menu[menu.index("// ---- Freeze world AI (round 22)"):menu.index("void tickPeople(int activePage) {")]
assert "FREEZE_ENTITY_POSITION(p, TRUE)" in fz and "SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE)" in fz
assert "TASK::TASK_STAND_STILL(p, -1)" in fz and "ENTITY::FREEZE_ENTITY_POSITION(v, TRUE)" in fz
assert "v == myVehicle()" in fz and "isGuard(" in fz and "PED::IS_PED_A_PLAYER(driver)" in fz, "never you, your car, guards"
assert "kFreezeAiMax" in fz and "ENTITY::FREEZE_ENTITY_POSITION(p, FALSE)" in fz and "ENTITY::FREEZE_ENTITY_POSITION(v, FALSE)" in fz
assert "tickFreezeAi(self, now);" in menu
assert 'risky(onOff("Freeze world AI", &g_freezeAi' in menu, "Freeze world AI is a risky row (out of Labs 2026-12-20)"
lo = menu[menu.index("void peopleLabsOff() {"):menu.index("void backToLastPlace() {")]
assert "freezeAiRelease();" not in lo, "Freeze world AI left Labs 2026-12-20: Labs OFF leaves it on"
print("round 22 checks PASS")

# VINCØ, mod menu and mod loader. The page Credits & Legal says in short what CREDITS.md, NOTICE.md and docs/LEGAL.md say: who showed the way,
# whose parts are included, the licence, the rights in the game.
vinco_ui = (ROOT / "menu/vinco_ui.h").read_text(encoding="utf-8")
assert 'kBrandName = "VINC\\xC3\\x98"' in vinco_ui and '"mod menu and mod loader"' in vinco_ui
assert '"VINCO"' not in vinco_ui, "header shows the new brand"
assert 'createTexture("VINCO_Logo.png")' in menu and "frame.logo = logo >= 0;" in menu
assert "case CREDITS_P:" in _parents and "case THANKS_P:" in _parents, "credits: SETTINGS > About"
assert 'g_book.sheets[CREDITS_P] = {"Credits & Legal"' in menu and "index != CREDITS_P" in menu
_credits = menu[menu.index("void buildCreditsPage() {"):menu.index("void buildThanksPage() {")]
for needle in ('headline("Inspired by")', 'headline("Libraries and data")', 'headline("Rights")', "as a menu on ViceHook by Ethan Aldrich", "ViceHook - Ethan Aldrich and contributors",
               "Kerosene - ACDevkit", "VISE - letilav0", "GTA VI NativeDB - modpapi and contributors (CC BY 4.0)", "MinHook - Tsuda Kageyu", "All rights to the game belong to Rockstar Games",
               "Section 106 UrhG", "Section 108a UrhG", "Directive 2004/48/EC", "Free of charge - no sale, no paid access", "PolyForm Noncommercial License 1.0.0", "six.mics.dev", "CREDITS.md"):
    assert needle in _credits, needle
# old names on purpose: these words may not come back
for old in ("Independent of ViceHook", "MIT licence itself allows", "ree software", "third_party", "ships as LICENSE"):
    assert old not in _credits, "the credits page still says: " + old
assert (ROOT / "assets/brand/VINCO_Logo.png").is_file()
print("rebrand contract ok")

# Special Thanks page (2026-12-11), HOME group, never saved/restored.
assert 'g_book.sheets[THANKS_P] = {"Special Thanks"' in menu and "index != THANKS_P" in menu
assert "To cyberleak" in menu and "To all the keyboard pirates out there" in menu
print("thanks page ok")

# ---- Round 23 (2026-12-11): the user's test list --------------------------------------------------------------
for row in ('onOff("Infinite underwater breath", &g_infiniteBreath)', 'buttonFor("Clean player (blood, dirt, wet, sweat)"',
            'onOff("Explosive ammo cheat (game\'s own)"', 'onOff("Fire ammo cheat (game\'s own)"',
            'oneOf("Impact effect", &g_impactMode', 'onOff("Return on arrest or death", &g_bodyAutoReturn)'):
    assert plain(row, menu), "round 23 out of Labs: " + row
assert "g_labs.breath" not in menu and "void peopleLabsOff() {\n    g_impactMode = 0;" not in menu

# breath is applied before the Labs gate, focus only with Labs ON
slow = menu[menu.index("if (g_infiniteBreath && me().valid())"):]
assert slow.index("if (g_infiniteBreath") < slow.index("if (!g_labsEnabled) return;")
assert "if (g_infiniteFocus && me().valid()) focusFill();" in menu, "round 24: out of Labs"
assert plain('onOff("Infinite focus", &g_infiniteFocus)', menu) and "PLAYER::_0x74C5D2DAF356C98E(p, slot, 1.0f);" in menu
# arrest / death return only with the option


# weapon set: since 2026-12-13 given the game's way (giveWeapon), the cheat collection is ignored for the player
assert plain('buttonFor("Give selected weapon set", [] { giveWeaponSet(); })', menu) and "giveWeaponSetGame(set)" in menu
# shockwave: the counts are in the message: tests/throwstest.cpp

# character replacer: Lab + risky, Labs-gated tick, retry pause, known Kyle key rule
assert 'risky(lab(oneOf("Character replacer: Jason", &g_replaceWith[0]' in menu
assert 'risky(lab(oneOf("Character replacer: Lucia", &g_replaceWith[1]' in menu
assert "if (g_labsEnabled) tickCharacterReplace();" in menu and "g_replaceTries.resting(now)" in menu
assert '{"Mandy", "cs_mandy", 0x95460BFDB3907738ull}' in menu
# 2026-12-22: no native sets it, the game's own function does: a Lab row that checks the code first and keeps the lock right
assert 'lab(oneOf("Character height", &vhheight::g_pick' in menu and '#include "character_height.inc"' in menu
_ch = (ROOT / "menu" / "character_height.inc").read_text(encoding="utf-8")
assert _ch.count("!vinco::image::at(function)") == 1 and "g_faulted = true;" in _ch and "if (held)" in _ch
print("round 23 checks PASS")

# ---- Round 24 (2026-12-11): phone guard, aim memory, Hulk undo, My vehicles ------------------------------------
from pathlib import Path as _P

assert plain('onOff("Block the phone while borrowed", &g_phoneGuard)', menu) and "bool g_phoneGuard = true;" in menu
guard = menu[menu.index("void tickPhoneGuard() {"):]
guard = guard[:guard.index("\n}\n")]
assert "if (g_phoneGuard && transformed()) blockPhoneKeys();" in guard
_keys = menu[menu.index("void blockPhoneKeys() {"):]  # the talk window asks for the same (notes.inc, 2026-12-29)
_keys = _keys[:_keys.index("\n}\n")]
assert "blockGameKey(vk)" in _keys and "blockGameInput(VH_BLOCK_PAD_DPAD_UP)" in _keys

assert 'line.action == "dpadup") keys = line.keys;' in menu and 'keys = vodka ? "Up" : "Up, 1";' in menu
assert "constexpr uint64_t kAimKept = 30000;" in menu and "if (g_open || now < next) return;" in menu and "g_lastAimed" not in menu, "one memory for what was aimed at"
assert plain('buttonFor("Hulk form: undo", [] { backToStoryCharacter(false); })', menu)
assert plain('oneOf("Emote", &g_emoteIndex', menu) and plain('oneOf("Shockwave radius"', menu)
assert "Works in game 2026-12-11 (Jason as Mandy), but" in menu
assert plain('oneOf("My vehicle", &g_myVehIndex', menu) and 'lab(onOff("Auto-add my vehicles", &g_myVehAuto)' in menu
assert "if (!g_myVehAuto || !g_labsEnabled) return;" in menu and 'myVehiclesAddCurrent("registered", true);' in menu
assert "if (item.oneOf.at == &g_myVehIndex) return false;" in menu
print("round 24 checks PASS")
assert '"HOW TO USE: aim at the person (right mouse button), then open the menu with F4 and pick this row' in menu, "round 24: how-to note on Become the person"
print("round 24 how-to note ok")

# ---- Clothing Library (2026-12-11) ------------------------------------------------------------------------------
_root = _P(__file__).resolve().parent.parent
assert 'g_book.sheets[CLOTHING_LIBRARY_P] = {"Clothing Library"' in menu and "page == CLOTHING_LIBRARY_P ||" in menu

assert 'drawAtlasTile("clothing", "native_hash32", hash, vhui::cardImageRect(r))' in menu
assert 't == "clothing"' in (_root / "menu" / "thumb_atlas.h").read_text(encoding="utf-8")
assert "pitch < 30.f ? 10.5f : 12.5f" in (_root / "menu" / "vinco_ui.h").read_text(encoding="utf-8"), "long category lists fit"

_ctsv = _root / "VINCO_Clothing.tsv"
# The list of clothes is read from the running game (menu/clothes_live.h); this file only has names for pieces the game has no words for.
_rows = [l.split("\t") for l in _ctsv.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")] if _ctsv.exists() else []
assert "vhclothes::want();" in menu and "vhclothes::tick(GetTickCount64());" in menu and all(len(r) == 3 and r[1] for r in _rows)




assert len({r[0] for r in _rows}) == len(_rows), "one row per item id"


# round 25 (2026-12-12): Home tabs, guards hold ground, select everyone nearby
assert "    {{MAIN},\n" in menu and "case CHANGELOG_P: return SET_ABOUT_P;" in _parents, "credits and changelog under SETTINGS > About"
# what makes a guard hold its ground: tests/guardstest.cpp



assert 'onOff("Stand your ground (no fleeing)", &g_guardsStand' in menu
assert 'onOff("Select everyone nearby", &g_peopleSelectAll' in menu
assert "if (g_peopleSelectAll) return crowd(name.c_str(), f);" in menu
print("round 25 checks PASS")

# round 26 (2026-12-12): People Nearby + Bodyguards out of Labs (Freeze world AI stays a Lab row)
_pp = menu[menu.index("void buildPeoplePages() {"):menu.index("g_book.sheets[SQUAD_P] = ")]
assert _pp.count("lab(") == 3 and 'risky(onOff("Freeze world AI"' in _pp and plain('oneOf("Freeze world AI radius"', _pp)
assert "if (!g_markSelected && !g_markGuards) {" in menu
print("round 26 checks PASS")
assert 'note("Clothing pictures - viced.gg and GTA Fits"' in menu, "clothing picture sources are credited"
print("clothing credit checks PASS")

# wardrobe (2026-12-12): ADD TO WARDROBE [Lab] through the booking module
_w = menu[menu.index("void wardrobeAdd(const ClothingItem& c) {"):]
_w = _w[:_w.index("\n}\n")]
assert "if (before > 0) return" in _w and "bodyWho()" in _w and "vhclothes::isFor(c.who, me_)" in _w, "never twice, only for its character"
assert _w.index("if (before > 0) return") < _w.index("wardrobeBook(c, before)") and "vinco::ledger::wardrobeIn(c.hash)" in menu, "through the ledger (its checks: ledgertest)"
assert "add.clickable = g_labsEnabled;" in menu and "if (g_labsEnabled && g_clothSelection >= 0" in menu, "Lab only"
assert "now - g_wardrobeArmedAt > 4000" in menu, "two clicks"

print("wardrobe checks PASS")

_an = menu[menu.index("void tickAnimalsIgnore(ULONGLONG now) {"):]
_an = _an[:_an.index("\n}\n")]
assert "PED::IS_PED_HUMAN(p) || isGuard(p)" in _an and "g_labsEnabled" in _an, "animals only, never guards, Lab"
assert 'lab(onOff("Animals ignore me (hunting)", &g_animalsIgnore, [](bool on) { if (!on) animalsIgnoreRelease(); })' in menu
print("animals ignore checks PASS")

# 2026-12-14: the velocity push was replaced by the game's move-speed multiplier (round 29 checks below).

print("fast run checks PASS")

assert 'risky(onOff("Freeze mission timers", &g_freezeTimers' in menu and "if (item.onOff.at == &g_freezeTimers) return false;" in menu

print("timer freeze checks PASS")

# 2026-12-13: positions, props, saved cars, second keys, settings file (menu/platform_pages.inc).
_root = _P(__file__).resolve().parent.parent
_inc = (_root / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
_tail = re.sub(r'#include "(?:release_test|esc_menu)\.inc"[^\n]*\n', "", menu)  # release-test: the line goes with the tab
assert '#include "platform_pages.inc"\n#include "extra_rows.inc"\n#include "row_keys.inc"\n#include "mod_library.inc"\n' in _tail
assert _tail.index('#include "mod_library.inc"') < _tail.rindex("}  // namespace") < _tail.index("int vincoStart(const VincoHook* hook)"), "inc inside the menu's namespace"
for fn in ("rebuildPositionsPage", "buildLandmarksPage", "rebuildPropEditorPage", "rebuildSavedCarsPage",
           "buildWeaponGivePage", "rebuildKeysPage", "buildAboutPage", "tickSettingsWatch", "textEditKey"):
    assert f"void {fn}(" in _inc or f"bool {fn}(" in _inc, fn
assert "giveWeapon(me(), w->item)" in _inc and "getVehicleParts(v, parts.data()," in _inc and "GetProcAddress(" not in _inc, "the hook's table, nothing by name"
assert "if (!g_allowLibrarySpawn) return notify(" in _inc.split("void propLoadSet()")[1].split("\n}")[0], "prop sets need the spawn switch"
assert "for (auto& pressed : g_pressed) InterlockedExchange(&pressed, 0);" in menu, "#18: presses during a long action"




assert "if (vk == VK_F4 && k != actOpen && k != actMenu) return \"F4 opens the menu\";" in _inc
print("platform pages checks PASS")
assert "lh::Host g_lua(g_luaGame);" in _inc and "g_lua.loadAll(scriptsFolder().wstring())" in _inc, "Lua mods"

print("lua mods checks PASS")
_inc2 = (_root / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
assert "int giveWeaponSetGame(int set) {" in _inc2 and "_GIVE_WEAPON_COLLECTION_TO_PED(me()" not in menu, "player sets via giveWeapon"
assert 'opensPage("Saved Positions (named, kept on disk)", POSITIONS_P)' in menu and '"Save position "' not in menu, "old slots gone"
assert "void wardrobeAddAllShown()" in menu and "HIT_CLOTH_ADD, 1, true}" in menu and "if (it->arg == 1) {" in menu, "add all shown"
assert '{"25 mph", "35 mph", "50 mph", "60 mph", "80 mph"}' in menu and '"%.0f mph"' in menu, "mph"
print("round 28 checks PASS")

# ---- round 29 (2026-12-14) -----------------------------------------------------------------------------------------
_held = menu[menu.index("void tickHeld() {"):]



assert plain('onOff("Run indoors (apartments)", &g_runIndoors, [](bool on) { if (!on) runIndoorsRelease(); })', menu)
assert "_UNNAMED::_0x4670BDA1B8A2937B()" in menu, "Fast run OFF resets the multiplier"


_cm = (_root / "CMakeLists.txt").read_text(encoding="utf-8")

print("round 29 checks PASS")
_sw = menu[menu.index("void sweepProps(const ScanContext& ctx) {"):]
_sw = _sw[:_sw.index("\n}\n")]
assert "processEntity(e, vhdiscovery::ExpectedKind::Any, ctx, \"sweep\", nullptr)" in _sw and "std::min(40.f, ctx.policy.maxDistance)" in _sw
assert "if (g_propSweep && g_labsEnabled) sweepProps(ctx);" in menu, "prop sweep runs in the scan, Labs only"
assert 'lab(onOff("Prop sweep (find props without aiming)", &g_propSweep)' in menu
print("prop sweep checks PASS")
# garage experiment (2026-12-14): Lab + risky, code bytes checked, save backed up before any write
assert plain('buttonFor("Garage: list garages and cars"', menu)
_gc = menu[menu.index("void garageCopyToFreeSpot() {"):]
_gc = _gc[:_gc.index("\n}\n")]


print("garage experiment checks PASS")

# Mini bar (2026-12-16): optional second design; the full-screen menu stays the default, and every row is a real row.
import re as _re
assert "int g_panelStyle = 0;" in menu and "bool g_miniPlay = true;" in menu, "full screen stays the default, the bar lets you play on"
assert 'oneOf("Panel style", &g_panelStyle, {"Full screen", "Mini bar (left)"}' in menu
assert "if (miniShown()) {" in menu and "drawHubChrome(activePage);" in menu, "both designs are drawn"
_rows = _re.findall(r'\{(\w+_P), "([^"]+)", (?:nullptr|"([^"]*)")\}', mini)
assert "g_miniFull" not in menu + mini, "one state only: the style switches at once"
assert "bool miniShown() { return g_panelStyle == 1; }" in mini and "overlaySetMouseMode(!miniPlayThrough());" in mini
assert "case HIT_MINI_SWITCH:" in menu and "setPanelStyle(1);" in menu and "kinds.mini = HIT_MINI_SWITCH;" in menu
assert "from the next F4" not in menu and "for the next start" not in menu, "no setting waits for a restart"
assert "[](int) { driveRetune(); }" in menu and "loadSettingsNow();" in menu
assert len(_rows) == 81 and "kTabs = 7, kRows = 10" in (ROOT / "menu" / "mini_ui.h").read_text(encoding="utf-8"), f"7 tabs, 81 rows that scroll (2026-12-21), found {len(_rows)}"



print("mini bar checks PASS")

# Body armour (round 31): armour exists only with a vest on; never report "filled" without reading it back.
arm = (ROOT / "menu" / "features" / "armour.h").read_text(encoding="utf-8")
assert "Labs: armour filled" not in menu and "armourStart(false)" in menu and "armourKeep(me())" in menu





assert "kVest[] = {0x63EEBFA8u, 0xAA9DECEFu}" in arm
# one for each body; what happens with it: tests/dressertest.cpp
assert "g.vest = kVest[" in (ROOT / "menu" / "features" / "armour.cpp").read_text(encoding="utf-8")
print("armour checks PASS")

# ---- round 32 (2026-12-16): running, riot levels, civil war, 20 guards, body shape cost ------------------------------
run = (ROOT / "menu" / "run.inc").read_text(encoding="utf-8")
riot = (ROOT / "menu" / "riot.inc").read_text(encoding="utf-8")
sdk = (ROOT / "sdk/vinco/natives.h").read_text(encoding="utf-8")




# people the menu creates for the war: known models, removed on OFF, Labs OFF and far away, never saved as a setting
_names = (ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8")


assert riot.count("stopFighting();") == 2 and "distanceBetween(ENTITY::GET_ENTITY_COORDS(t.ped, FALSE), at) > 130.f" in riot
assert "if (known || isGuard(p) || !PED::IS_PED_HUMAN(p)) continue;" in riot, "bodyguards never fight for a side"
assert 'risky(lab(onOff("Civil war", &g_war' in menu and "if (!g_war) return;" in menu and "g_rioters" not in menu
assert "if (item.onOff.at && *item.onOff.at) confirmedByUser = true;" in menu, "OFF asks nothing"
# bodyguards: one limit, the game's group gets seven at most: tests/guardstest.cpp


# body shape: no system call per read, the control list is looked up once per store, time budget


# confirmed in game 2026-12-16: out of Labs, kept by Labs OFF
for row in ('onOff("Allow six stars"', 'onOff("Stomp on landing"', 'onOff("Keep the tank full (refill)"', 'oneOf("Nitrous capacity"',
            'onOff("Infinite nitro (needs a nitro kit)"'):
    assert plain(row, menu), row
_off = menu[menu.index("void round20LabsOff() {"):]
assert "g_stompLanding = false" not in _off[:_off.index("\n}\n")] and "g_labs.nitro = nitro;" in menu

print("round 32 checks PASS")

# ---- round 33 (2026-12-17): riot and war rework, requests without waiting, confirmed rows ------------------------------
_think = riot[riot.index("void thinkFighter("):riot.index("// ---- Civil war\n")]
assert "if (!tooFar && !idle && !longFight) return;" in _think and riot.count("TASK::TASK_COMBAT_PED(") == 1, "a fight is not interrupted"
assert "done < 4" in riot and "return;  // the scan is enough work for one frame" in riot, "a few people per frame"
assert "if (frame == s_frame) return;" in riot and "tickPendingTroop();\n    if (!(g_war" in riot, "a late troop is taken back after the end"

for row in ('buttonFor("Fill body armour now"', 'onOff("Infinite body armour"', 'buttonFor("Lightning strike (where I look)"', 'oneOf("Auto-drive style"'):
    assert plain(row, menu), row
_slow = menu[menu.index("void tickLabsSlow() {"):]
assert _slow.index("armourKeep(me())") < _slow.index("if (!g_labsEnabled) return;"), "armour works without Labs"

# 2026-12-22: the menu's own spawns ask without waiting too, and never ask for one they have no place for
_lib = menu[menu.index("void spawnLibraryRecord(int page, int recordIndex) {"):]
_lib = _lib[:_lib.index("\n}\n")]
assert _lib.index("libraryPedsFull()") < _lib.index("spawnVehicleSoon(") < _lib.index("spawnVehicle(key") and "spawnObjectSoon(" in _lib

print("round 33 checks PASS")

# ---- round 34 (2026-12-17): mini bar while driving, numpad with NumLock off --------------------------------------------
for k, v in (("VK_CLEAR", "actChoose"), ("VK_HOME", "actPageBefore"), ("VK_INSERT", "actBack"), ("VK_DELETE", "actNextPart")):
    assert f"{{{k}, {v}}}" in menu
assert "right || pageUp ? 1 : left ? -1 : 0" in mini and "VK_CLEAR, VK_HOME, VK_END, VK_INSERT" in mini
assert '"\\nbarplay="' in menu and '"miniplay=1"' not in menu, "the old default OFF is not read back"

print("round 34 checks PASS")

# ---- round 35 (2026-12-17): garage experiment reads without the region query, bounded wait, control row ----------------
_gi = menu[menu.index("std::vector<vhgarage::InvItem> items(uint64_t inventory) {"):]



assert 'risky(buttonFor("Garage: copy the car into a free spot"' in menu
print("round 35 checks PASS")

# ---- round 37 (2026-12-17): the user chooses car and garage; only a spare copy can be removed ----------------------------
assert plain('oneOf("Garage: car", &g_garageCarIndex, {"Automatic"})', menu) and plain('oneOf("Garage: garage", &g_garageIndex', menu)
assert "item.oneOf.at == &g_garageCarIndex || item.oneOf.at == &g_garageIndex) return false;" in menu, "never restored into another save"
_rc = menu[menu.index("void garageRemoveChosen() {"):]
_rc = _rc[:_rc.index("\n}\n")]


print("round 37 checks PASS")

# ---- rounds 38-40 (2026-12-17): one switch for 10 spots in every garage -------------------------------------------------
assert 'risky(lab(onOff("All garages: 10 spots", &g_garageTen' in menu
for _gone in ('buttonFor("Garage slots: read limits', 'into an extra spot", []', 'to 3 spots", []', 'beyond the limit", []', 'counts the new spots", &'):
    assert _gone not in menu, _gone
_mt = menu[menu.index("bool makeTen(bool quiet) {"):]
_mt = _mt[:_mt.index("\n}\n")]
assert _mt.index("localInventory(") < _mt.index("offeredSpots(ten) != 10") < _mt.index("backUpSaves(") < _mt.index("now == own") < _mt.index("writeGameBytes(g.ptr + kItemDef, &ten, 8)") < _mt.index("check == ten"), "checks, backup, write, read back"
assert "!g.real || g.spots >= 10" in _mt, "the parking of a safehouse is left alone"
# Code review, round 2 (2026-12-25): while the save protection asks, the garages stay to be done, and nobody is asked twice
assert "vhsaves::sayNow() == vhsave::Guard::ASKS" in _mt and _mt.rstrip().endswith("return !asked;"), "a question that is open is no answer"
_tt = menu[menu.index("void tickTen() {"):]
_tt = _tt[:_tt.index("\n}\n")]
assert _tt.index("vhsaves::sayNow() == vhsave::Guard::ASKS") < _tt.index("made = makeTen("), "tickTen waits for the answer"
# 2026-12-25: the lists stand in menu/garage_lots.h (tests/garagelotstest.cpp plays them); menu.cpp hands in the guarded reads and writes
_lots = (ROOT / "menu" / "garage_lots.h").read_text(encoding="utf-8")
_ul = _lots[_lots.index("inline void useLots(const LotsMemory& m, LotsPatch& p, bool longer) {"):]
_ul = _ul[:_ul.index("\n}\n")]
assert "sehCopyBytes, writeGameBytes," in menu[menu.index("const vhgarage::LotsMemory kLotsMemory{"):][:200], "the game's memory through the guarded reads and writes only"
assert "now != (longer ? p.oldList : p.newList)" in _ul, "only over a list that is known"
assert _ul.index("&p.newList, 8") < _ul.index("&p.newCounts, 4") and _ul.index("&p.oldCounts, 4") < _ul.rindex("&p.oldList, 8"), "the count never exceeds the list"
_tl = menu[menu.index("void tickTen() {"):]
_tl = _tl[:_tl.index("\n}\n")]
_tl = _tl[_tl.index("if (g_lotsHeldBack) return;"):]  # 2026-12-19: a load is noticed first, above this (load crash guard)
assert _tl.index("!g_garageTen") < _tl.index("!g_labsEnabled") < _tl.index("GET_IS_LOADING_SCREEN_ACTIVE()") < _tl.index("makeTen(true)") < _tl.rindex("syncLots();")

print("round 40 checks PASS")

# Round 41 checks (2026-12-18): Kerosene ports, teleport dry ground, map fog, nitro guard, auto-drive, DLL rescan.
ports = (ROOT / "menu" / "items_weather_map.inc").read_text(encoding="utf-8")
assert '#include "items_weather_map.inc"' in menu





assert 'lab(onOff("Fix game weather"' in menu

assert "0x1B95E258670B3C14ull, FALSE" in menu, "map fog comes back when the switch is off"
assert "bool boostCrashModel(const Vehicle& v)" in menu and menu.count("boostCrashModel(v)") >= 3

print("ui_contract_test round 41 checks: PASS")

# Second key to open and close the menu (2026-12-18, issue #2): F4 always works; the second key is a Menu Keys row,
# saved in VINCO_Keys.ini, not queued as a Lua hotkey and held back from the game while it closes the menu.
_up = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
assert '{actMenu, "Open / close menu", "", \'B\'},' in (ROOT / "menu/keys_core.h").read_text(encoding="utf-8") and "using vhmenukeys::kMenuKeys;" in _up, "open key is a Menu Keys row, B as second key by default (2026-12-19)"
assert 'if (vk == VK_F4 && k != actOpen && k != actMenu) return "F4 opens the menu";' in _up, "F4 only opens the menu, nothing else (both keys can be changed since issue #16)"


assert "return (g_secondKey[actMenu] && keyDownRaw(g_secondKey[actMenu])) || (g_secondKey[actOpen] && keyDownRaw(g_secondKey[actOpen]));" in menu

print("open key checks PASS")

# Built-in Lua mods, the Lua API, fast regeneration, police siren (2026-12-18).
_lh = "\n".join(f.read_text(encoding="utf-8") for f in sorted((ROOT / "menu" / "lua").glob("*.cpp")))  # the Lua host
_lhh = (ROOT / "menu" / "luahost.h").read_text(encoding="utf-8")




assert "Ethan Aldrich" in (ROOT / "CREDITS.md").read_text(encoding="utf-8"), "who had the first Lua interface stands in the credits"





assert 'menuFile(L"VINCO_LuaMods.ini")' in _platform_inc and "g_lua.setOn(i, want);" in _platform_inc, "switch is live and kept"
# One place switches a mod, for its row, for the library and for vh.row: message and first guide wait until it runs (tests/luarowstest.cpp).
assert "vhguide::tick();" in _platform_inc and '#include "lua/mod_switch.inc"' in _platform_inc
assert _platform_inc.count("vhguide::firstTime(") == 2 and _platform_inc.count("switchLuaMod(") == 2 and _platform_inc.count("reloadLuaMod(") == 2, "no first guide and no switch of a row beside it"
assert "switchLuaMod(i, want);" in (ROOT / "menu" / "mod_library.inc").read_text(encoding="utf-8")
assert "tellLuaSwitches();" in (ROOT / "menu" / "forward" / "L-F.wishes.inc").read_text(encoding="utf-8")
assert _platform_inc.count("reloadSavedLuaMods(") == 2 and _platform_inc.count("g_lua.changed()") == 1 and _platform_inc.count('"Live reload: ') == 1, "live reload tells it in the same place"
# The release test puts every colour word of vh.marker_colour on the map: one run of the game proves or refuses the whole table.
_colour_words = re.search(r"kColours\[\] = \{(.*?)\};", (ROOT / "menu" / "marker_colours.h").read_text(encoding="utf-8"), re.S)[1]
_colours_shown = re.search(r"kMarkerColours\[\]\[kColoursInPicture\] = \{(.*?)\};", (ROOT / "menu" / "marker_probe.inc").read_text(encoding="utf-8"), re.S)[1]
assert sorted(re.findall(r'"(\w+)"', _colour_words)) == sorted(re.findall(r'"(\w+)"', _colours_shown)), "a colour nobody looks at in the game"
assert "tickLuaEvents();\n    vhguide::tick();\n    if (g_luaLoaded && !waits) vhsaves::beforeFrame(), vhback::beforeFrame();\n    g_luaShapes.clear(), g_luaArrows.clear(), vhhung::g_hung.clear(), g_luaOver = {};  // a mod draws again every frame; switched off or failed, its shapes go at once\n    g_lua.frame(waits || (g_luaStillAt != 0 && ((!g_open && !vhscreens::up()) || luaRests())));\n    tickLuaMarkers();" in _platform_inc
assert '#include "forward/L-F.game.inc"' in _platform_inc
assert "&& giveWeaponTo(who, weapon);" in (ROOT / "menu" / "forward" / "L-F.game.inc").read_text(encoding="utf-8"), "vh.give_weapon is the menu's own give"
for mod in ("partner", "better-life/parts/map-markers"):
    man = (ROOT / "mods-builtin" / "scripts" / mod / "manifest.ini").read_text(encoding="utf-8")
    assert "default = off" in man and "min_vinco = 1.0.0" in man, mod
    assert "c:\\users" not in man.lower() and "@" not in man, "no private paths or mail in a shipped manifest"
partner = (ROOT / "mods-builtin" / "scripts" / "partner" / "main.lua").read_text(encoding="utf-8")
assert not re.search(r"[äöüß]|Partner rufen|Notwehr|Liegeplatz", partner), "the shipped partner mod is in English"


_export = ROOT / "tools" / "export_public_repo.py"  # maintainer-only: not in the public repository
if _export.is_file():
    assert '"mods-builtin/"' in _export.read_text(encoding="utf-8")
_ports = (ROOT / "menu" / "items_weather_map.inc").read_text(encoding="utf-8")

assert "SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER" not in _ports.replace("recharge multiplier native", ""), "the native that did nothing stays out"

assert 'onOff("Fast health regeneration", &g_fastRegen)' in menu and 'buttonFor("Police siren on / off"' in menu
print("built-in mods, Lua API, regen, siren checks PASS")

# Crash on loading a save (2026-12-18): the longer garage spot lists (our memory) are never in place while the game
# stands still (pause menu), shows a loading screen or fades out, and come back only 15 s after it runs again.
_gl = menu[menu.index("bool lotsMustRest() {"):]
_gl = _gl[:_gl.index("\nvoid tickTen() {")]
assert "MISC::GET_FRAME_COUNT()" in _gl and "DLC::GET_IS_LOADING_SCREEN_ACTIVE()" in _gl and "CAM::IS_SCREEN_FADED_OUT()" in _gl
assert "g_lotsRestUntil = now + 15000;" in _gl and "vhgarage::holdLotsBack(kLotsMemory, g_lotsPatches)" in _gl
_hb = _lots[_lots.index("inline bool holdLotsBack("):]
assert "useLots(m, p, false);" in _hb[:_hb.index("\n}\n")] and "patches.clear()" not in _hb[:_hb.index("\n}\n")], "held back, and the records stay"

_tt = menu[menu.index("void tickTen() {"):]
assert _tt.index("if (g_lotsHeldBack) return;") < _tt.index("syncLots();"), "no longer list comes back while held back"
print("load crash guard checks PASS")
_tt2 = menu[menu.index("void tickTen() {"):]
assert _tt2.index("DLC::GET_IS_LOADING_SCREEN_ACTIVE()") < _tt2.index("if (g_lotsHeldBack) return;"), "a load is noticed while the lists are held back"
assert "newPlayer ||" in _tt2 and "stillTicks >= 2" in menu
print("re-apply after load checks PASS")

# 2026-12-19, round 2 of the built-in mods: money, dark screen and keys for Lua; six more built-in mods.


assert 'intArg(L, 1, 1, 5000)' in _lh and 'intArg(L, 1, 1, 20000)' in _lh, "Lua money stays in small steps"
assert "vinco::ledger::walletForMod(amount, " in _platform_inc and "vinco::ledger::walletForMod(-amount, " in _platform_inc, "a mod's money goes through the ledger"
_dim = _platform_inc[_platform_inc.index("void drawLuaDim() {"):]
assert "now - g_luaDim.lastCall > 30000" in _dim, "a dark screen lifts by itself"
assert _platform_inc.count("liftLuaDim();") >= 2, "switching a mod off or reloading lifts it"
assert "drawLuaDim();  // a Lua mod's dark screen" in menu
for _m in ("pet", "courier", "bounty", "better-life/parts/home"):
    _dir = ROOT / "mods-builtin" / "scripts" / _m
    _man = (_dir / "manifest.ini").read_text(encoding="utf-8")
    _src = (_dir / "main.lua").read_text(encoding="utf-8")
    assert "default = off" in _man and "author = VINCØ" in _man, _m
    assert "_INITIATE_SCREEN_FADE_OUT" not in _src and "DELETE_ENTITY" not in _src, _m + ": no guessed or pointer natives"
print("built-in mods round 2 checks PASS")

# 2026-12-19: police and service vehicles, uniforms, no key needed, marker look, three more built-in mods.
_svc = (ROOT / "menu" / "service_vehicles.inc").read_text(encoding="utf-8")
assert '#include "service_vehicles.inc"' in menu and '#include "uniforms.inc"' in menu




assert "svc::spawnSelected();" in menu and "svc::policeLookOnMyCar();" in menu and "svc::prepareForWorkshop();" in menu
assert "vhuni::wearChosenLook();" in menu and "vhuni::toWardrobe();" in menu and "&vhuni::g_keep" in menu
_uni = (ROOT / "menu" / "uniforms.inc").read_text(encoding="utf-8")






# A vehicle the menu makes needs no key, from the start. The unlocking itself: tests/fleettest.cpp. Here: every place that makes one for the
# player or for a mod tells rememberSpawn, and that hands each vehicle over to be unlocked, whatever the functions on the way are called.
_all = {f: unwrap_perf(f.read_text(encoding="utf-8")) for f in sorted((ROOT / "menu").rglob("*.*")) if f.suffix in (".cpp", ".inc", ".h")}
_remember = _all[ROOT / "menu" / "menu.cpp"].split("void rememberSpawn(const Entity& e, std::string what, uint64_t key", 1)[1].split("\n}\n")[0]
_hand = re.search(r'if \(what == "vehicle"\) (\w+)\(e\);', _remember)
assert _hand, "rememberSpawn hands a vehicle over"
_does = [m for t in _all.values() for m in re.findall(rf"\bvoid {_hand[1]}\(const Vehicle& v\) \{{ if \(g_noKeySpawned\) vinco::fleet::(\w+)\(v, GetTickCount64\(\)\); \}}", t)]
assert len(_does) == 1 and f"void {_does[0]}(const Vehicle&" in (ROOT / "menu/features/fleet.h").read_text(encoding="utf-8"), "... to the unlocking, unless the player switched it off"
assert f"fleet::{_does[0]}(" in (ROOT / "tests/fleettest.cpp").read_text(encoding="utf-8"), "... which has its test"
assert any("bool g_noKeySpawned = true;" in t for t in _all.values()), "on from the start"
# Two ways to make one. spawnVehicle() waits: rememberSpawn stands behind it in the same function. spawnVehicleStart() and the like only ask for it, and it arrives in
# another function in a later tick: each such place stands here, with the function where its vehicle arrives and what has to be said there. A new place
# has to be added, and with it where it hands its vehicle over.
_ARRIVES = {
    ("menu.cpp", "spawnLibraryRecord"): ("void tickPendingLibrarySpawns() {", "if (ok) rememberSpawn(created, s.kind, s.key);"),
    ("fleet.cpp", "startSpawn"): ("void tickJob(uint64_t now) {", 'else host::rememberSpawn(j.made, "vehicle", j.model)'),
    ("fleet.cpp", "startHidden"): ("void tickJob(uint64_t now) {", "if (unseen) j.hidden = true, hide(j.made);"),  # nobody ever sees or drives that one
    ("scene.inc", "askForVehicle"): ("bool ready(const Job& j) override {", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);"),  # a stranger's, the game's own again seconds later
}
def _not_handed_over(files):  # file name -> text; the answer: what is wrong, how many places wait, which do not
    wrong, waiting, asked = [], 0, []
    for name, text in files.items():
        if re.search(r"^(?:release_|\w+_probe\.inc)", name):
            continue  # the tests in the game make their own cars and take them away again
        text = re.sub(r"//[^\n]*", "", text)
        for call in re.finditer(r"(?<!BOOL )\bspawnVehicle\((?!uint64_t)", text):
            waiting += 1
            if "rememberSpawn(" not in re.split(r"\n\}", text[call.start():], maxsplit=1)[0]:  # up to the end of the function
                wrong.append(f"{name}: a vehicle is made and rememberSpawn is not told")
        for call in re.finditer(r"\b(?:spawnVehicleStart|spawnVehicleSoon|startVehicle)\b(?!\(uint64_t)", text):
            heads = re.findall(r"^\w[^\n;]*?\b(\w+)\([^\n]*\{", text[:call.start()], re.M)  # the function it stands in, whose head begins its line
            place = (name, heads[-1] if heads else "")
            if place == ("platform_pages.inc", "spawnVehicleSoon"):
                continue  # only another name for the first one
            asked.append(place)
            arrives, says = _ARRIVES.get(place, ("", ""))
            if not arrives:
                wrong.append(f"{name}, {place[1]}: a vehicle is asked for, and nobody knows where it is handed over (_ARRIVES)")
            elif arrives not in text or says not in text.split(arrives, 1)[1].split("\n}\n")[0]:
                wrong.append(f"{name}, {place[1]}: its vehicle is not handed over in {arrives}")
    return wrong, waiting, sorted(asked)
_texts = {f.name: t for f, t in _all.items()}
assert len(_texts) == len(_all), "two files of one name: the check would see only one of them"
_wrong, _makers, _asked = _not_handed_over(_texts)
assert not _wrong, _wrong
assert _makers >= 6 and _asked == sorted(_ARRIVES), f"the places that make vehicles are not found any more: {_makers}, {_asked}"
assert 'g_libraryPeds.push_back({ticket, key, "vehicle", ' in _texts["menu.cpp"], "the library's vehicle arrives as one"
# ... and the check does find a place that forgets it, of both kinds, and one that is new
for _name, _from, _to in (("fleet.cpp", 'host::rememberSpawn(j.made, "vehicle", j.model), ', ""), ("menu.cpp", "if (ok) rememberSpawn(created, s.kind, s.key);", ""),
                          ("extra_rows.inc", 'rememberSpawn(v, "vehicle", key);', ""),
                          ("extra_rows.inc", None, "\nvoid newPlace() {\n    g_ticket = spawnVehicleStart(1, at, 0.f);\n}\n"), ("fleet.cpp", None, "\nauto g_other = &spawnVehicleStart;\n")):
    assert _from is None or _from in _texts[_name], _from
    assert _not_handed_over({**_texts, _name: _texts[_name] + _to if _from is None else _texts[_name].replace(_from, _to)})[0], f"{_name}: a forgotten vehicle would not be noticed"
# its help says what the player gets; the moments are the code's own (kOpenEvery, kOpenFor in menu/features/fleet.cpp) and change there
_help = re.search(r'onOff\("No key needed for spawned vehicles", &g_noKeySpawned\)\.explain\(((?:\s*"(?:[^"\\]|\\.)*")+)\)', menu)
assert _help, "the row without a key has a help text"
_help = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', _help[1]))
assert "first seconds" in _help and not re.search(r"\d", _help), "no key needed: the help names no moments"
for _l in ("de", "es"):
    _said = [line.split(" => ", 1)[1] for line in (ROOT / "lang" / (_l + ".txt")).read_text(encoding="utf-8").splitlines() if line.startswith(_help + " => ")]
    assert len(_said) == 1 and not re.search(r"\d", _said[0]), ("no key needed: the help in the other language", _l, _said)


for _m in ("police-duty", "taxi", "speed-records"):
    _dir = ROOT / "mods-builtin" / "scripts" / _m
    _man = (_dir / "manifest.ini").read_text(encoding="utf-8")
    _src = (_dir / "main.lua").read_text(encoding="utf-8")
    assert "default = off" in _man and "author = VINCØ" in _man and "id = " + _m in _man, _m
    assert "DELETE_ENTITY" not in _src and "repeat" not in _src, _m + ": no pointer natives, no open loops"
print("police, uniforms and built-in mods round 3 checks PASS")

# 2026-12-19: the game's own hint box (menu/hud.inc), in-game guides for Lua mods, training values (menu/features/training)
_hud = (ROOT / "menu" / "hud.inc").read_text(encoding="utf-8")






assert "VINCO_Guides.ini" in _platform_inc and '"How Lua mods work"' in _platform_inc
_builtin = ROOT / "mods-builtin" / "scripts"
_mods = sorted(p.name for p in _builtin.iterdir() if (p / "main.lua").exists())
assert len(_mods) == 34, _mods
# every native a built-in mod names is in the list vh.native knows, namespace included
_known = dict(re.findall(r'\{"([A-Z_0-9]+::[^"]+)", 0x[0-9A-F]+ull, "(\w+)"', (ROOT / "menu" / "luanatives.h").read_text(encoding="utf-8")))
def _args(text, at):  # how many arguments follow a native's name in a call; None when the last one may be several
    depth, count, last, quote = 0, 0, "", ""
    for ch in text[at:]:
        if quote:
            quote = "" if ch == quote else quote
        elif ch in "\"'":
            quote = ch
        elif ch in "([{":
            depth += 1
        elif ch in ")]}":
            if depth == 0:
                return None if last.strip().endswith(("...", ")")) and ("..." in last or "unpack" in last) else count
            depth -= 1
        elif ch == "," and depth == 0:
            count, last = count + 1, ""
            continue
        last += ch
for _f in _builtin.rglob("*.lua"):
    _t = _f.read_text(encoding="utf-8")
    _bad = {x for x in re.findall(r'"([A-Z_]+::[A-Za-z_0-9]+)"', _t) if x not in _known}
    assert not _bad, f"{_f.parent.name}: no such native {_bad}"
    for _c in re.finditer(r'\b(?:n|native)\("([A-Z_]+::[A-Za-z_0-9]+)"', _t):
        _n = _args(_t, _c.end())
        assert _n is None or _n == len(_known[_c[1]]) - 1, f"{_f.parent.name}: {_c[1]} takes {len(_known[_c[1]]) - 1} arguments, not {_n}"
for _m in _mods:
    _g = (_builtin / _m / "guide.txt").read_bytes()
    _lines = [l for l in _g.decode("utf-8").splitlines() if l and not l.startswith("#") and not l.startswith("title:")]
    assert 1 <= len(_lines) <= 8 and _g.decode("utf-8").startswith("title: "), _m + ": a guide of 1 to 8 steps with a title"
    for _l in _lines:
        assert len(_l.encode("utf-8")) <= 255 and all(ord(c) >= 0x20 for c in _l), _m + ": step fits the hint box: " + _l
for _p in ("needs", "hardcore", "route-arrows", "cruise-control", "injuries", "economy", "police-supremacy", "home", "city-traffic", "street-life", "map-markers", "business", "friends", "people-talk", "conversations"):  # bundled in Better Life since 2026-12-21, no mods of their own
    assert not (_builtin / _p).exists() and (_builtin / "better-life" / f"parts/{_p}/main.lua").exists(), _p
    _lines = [l for l in (_builtin / "better-life" / f"parts/{_p}/guide.txt").read_text(encoding="utf-8").splitlines() if l and not l.startswith("title:")]
    assert 1 <= len(_lines) <= 8 and all(len(l.encode("utf-8")) <= 255 for l in _lines), _p




assert '"Set max (level 4)"' in menu and '"Set low (level 1)"' in menu and '"Freeze training (never drops)"' in menu

print("hud, guides and training checks PASS")

# 2026-12-19: performance log (menu/perf.inc)
_perf = (ROOT / "menu" / "perf.inc").read_text(encoding="utf-8")
assert "vhperf::tickBegin();\n        VH_PERF_CALL(\"handleInput\"" in menu_raw, "the tick is timed from its first part"
assert "vhperf::tickEnd();\n        WAIT(0);" in menu_raw, "and up to the wait, so the gap is the game's own frame"

assert 'VH_PERF_CALL("lua.frame", g_lua.frame(waits || (g_luaStillAt != 0 && ((!g_open && !vhscreens::up()) || luaRests()))));' in _platform_raw
assert "if (span < 60000" in _perf and "g_nextStallLine = now + 10000" in _perf and "g_nextSlowLine = now + 10000" in _perf, "rate-limited"
assert "gapMs > 5000" in _perf, "pause and loading screens are not counted as frames"
assert "VirtualQuery" not in _perf and "ofstream" not in _perf, "nothing heavy in the timer"
# Each VH_PERF site takes a line of the table the first time it runs; one more than the table has would share the last line with another part.
_perf_sites = sum(len(re.findall(r'\bVH_PERF(?:_CALL)?\("', f.read_text(encoding="utf-8"))) for f in sorted((ROOT / "menu").rglob("*.*")) if f.suffix in (".cpp", ".inc", ".h"))
_perf_room = int(re.search(r"constexpr int kMax = (\d+);", _perf).group(1))
assert 0 < _perf_sites <= _perf_room, f"every timed part has a line of its own: {_perf_sites} parts, room for {_perf_room}"
assert '"Performance: the last minute"' in menu
print("performance log checks PASS")

# Police car to keep (2026-12-19): the police car's parts go onto a normal car of the same model, trackers left out
_svc = (ROOT / "menu" / "service_vehicles.inc").read_text(encoding="utf-8")
assert 'buttonFor("Police car to keep (the one you sit in)", [] { svc::policeToKeeper(); })' in menu_raw








assert "not the car you sit in" in menu_raw
assert 'buttonFor("Make this police car mine (siren and look)", [] { svc::policeToKeeper(); })' in menu_raw
assert "svc::trackerCount(v) > 0" in menu_raw, "My vehicles points police cars to the keeper row"
print("police car to keep checks PASS")

# Stutter fix (2026-12-19): game writes check each memory region once, then copy under SEH
_write = (ROOT / "menu/game_write.h").read_text(encoding="utf-8")
_w = _write[_write.index("bool writeGameBytes(uint64_t address"):]
_w = _w[:_w.index("\n}\n")]
assert _w.index("for (const WritableRegion& r : g_writable)") < _w.index("VirtualQuery("), "known regions skip VirtualQuery"
assert "return sehWriteBytes(address, data, size);" in _w and "WriteProcessMemory" not in _write
assert "EXCEPTION_EXECUTE_HANDLER)" in _write[_write.index("bool sehWriteBytes"):_write.index("struct WritableRegion")]  # with the code kept, for _resetstkoflw


print("game write stutter checks PASS")

# Built-in mods review (2026-12-19): no home in a guarded tower, buyers get their money back; ground and spam fixes
_houses = (ROOT / "mods-builtin" / "scripts" / "better-life" / "parts" / "home" / "main.lua").read_text(encoding="utf-8")



assert 'RETIRED = {pegassi = {name = "Pegassi Residences penthouse", price = 19500}}' in _houses
assert "owed = owed + r.price" in _houses and "local function refund()" in _houses, "a retired home is paid back in full"
assert "math.min(5000, owed)" in _houses, "pay-ins stay within vh.cash_add's $5,000"
assert "math.abs(p.z - bestZ) <= NEAR_UP" in _houses, "standing at a home means about the same height too"
assert "local function buySpot()" in _houses and "SPOT_PRICE, MAX_SPOTS = 5000, 5" in _houses
assert "Pegassi" not in (ROOT / "mods-builtin" / "scripts" / "better-life" / "parts" / "home" / "guide.txt").read_text(encoding="utf-8")
_courier = (ROOT / "mods-builtin" / "scripts" / "courier" / "main.lua").read_text(encoding="utf-8")
assert "PLACE_ENTITY_ON_GROUND_PROPERLY\", job.recipient" in _courier
_pet = (ROOT / "mods-builtin" / "scripts" / "pet" / "main.lua").read_text(encoding="utf-8")
assert "paused until the next start" in _pet, "no note every 15 s when the dog cannot be called"
print("built-in mods review checks PASS")

# vh.find_model (2026-12-19 log: "Pet: dog model not found"): animals are named "Dog (crm_dog_...)" in the model
# dictionary; the name in brackets finds them too. Every model a built-in mod asks for is in the shipped dictionary.
_uf = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
assert 'const size_t open = name.rfind(" (");' in _uf and "name.substr(open + 2, name.size() - open - 3)" in _uf
_names = set()
for _line in (ROOT / "VINCO_ModelNames.tsv").read_text(encoding="utf-8").splitlines():
    _c = _line.split("\t")
    if len(_c) >= 4 and _c[1] == "spawn_key64" and _c[0] in ("vehicle", "ped", "animal", "object"):
        _names.add(_c[3])
        _m = _re.match(r".* \((.+)\)$", _c[3])
        if _m:
            _names.add(_m.group(1))
for _f in sorted((ROOT / "mods-builtin" / "scripts").glob("*/main.lua")):
    for _s in _re.findall(r'"((?:a|s|crm|csb|ig|u)_[a-z0-9_]+_\d\d)"', _f.read_text(encoding="utf-8")):
        assert _s in _names, f"{_f.parent.name}: model {_s} is not in VINCO_ModelNames.tsv"
print("lua find_model checks PASS")

# Library spawns of people and animals (2026-12-19 log: the waiting call held the menu 15.6 s): sent without waiting,
# reported by tickPendingLibrarySpawns within 20 s.
_menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
assert "if (const uint32_t ticket = spawnPersonSoon(key, position, heading)) {" in _menu

assert "const ULONGLONG waited = GetTickCount64() - s.since;" in _menu and "const bool late = waited >= kLibraryNeverLoaded;" in _menu  # the hook ends the ticket after 20 s; the menu waits for its answer
print("library spawn without waiting checks PASS")

# 2026-12-19: every Lua mod is marked as in testing (card, Lua scripts row, switch, guide); About opens from a tab.
_uf = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
assert 'it.caption = m.name + "  (in testing)";' in _uf
assert '", in testing)", [i] {' in _uf and '"IN TESTING (not confirmed in game yet). "' in _uf
assert "All Lua mods are still in testing" in _uf
# how many clothes there are says the running game (menu/clothes_live.h, tests/clotheslivetest.cpp): no number in a text
_layout = (ROOT / "menu" / "redesign_layout.inc").read_text(encoding="utf-8")
assert 'RD_OPEN("Clothing catalogue", CLOTHING_LIBRARY_P)' in _layout and not re.search(r'"[^"\n]*\d[.,]\d{3} items', _layout)
assert "i.read.live = g_clothesCount" in (ROOT / "menu" / "redesign_view.inc").read_text(encoding="utf-8") and "vhclothes::count()" in menu_raw
assert 'RD_OPEN("Versions, build, layer, log path", ABOUT_P)' in (ROOT / "menu" / "redesign_layout.inc").read_text(encoding="utf-8")
assert "All Lua mods are in testing" in (ROOT / "README.md").read_text(encoding="utf-8")
print("lua mods in testing checks PASS")

# VODKA as the test layer (2026-12-19): the phone guard reads VODKA's key file, the weather fix stays and notes the
# layer's own fix, the README carries the VODKA and Linux note, and overlapping rows are kept.
assert 'setting(L"LARP_MNK_BINDINGS")' in (ROOT / "menu" / "folders.h").read_text(encoding="utf-8") and "vhlayers::keyFile()" in menu_raw and "layerKeys()" in (ROOT / "menu" / "layers.h").read_text(encoding="utf-8") and 'keys = vodka ? "Up" : "Up, 1";' in menu_raw
# which key a word of the file means, the numpad's too: tests/keywordstest.cpp
assert "for (const auto& key : vhkeywords::keysOf(keys)) {" in menu_raw and "g_phoneKeys.push_back(key.code);" in menu_raw and "bool runsOnVodka()" in menu_raw
assert "VK_NUMPAD0 + i" in (ROOT / "tests" / "keywordstest.cpp").read_text(encoding="utf-8")
_kp = (ROOT / "menu" / "items_weather_map.inc").read_text(encoding="utf-8")


_readme = (ROOT / "README.md").read_text(encoding="utf-8")
assert "VINCØ is tested and developed on [VODKA](https://github.com/skuza-oss/vodka) since 2026-12-19." in _readme
assert "**Linux:** confirmed through Wine / Proton" in _readme and "stay in the menu, because other layers lack them" in _readme
assert "github.com/larpcity" not in _readme  # no link to the blocked repository
print("vodka layer checks PASS")

# B is the default second key to open and close the menu (2026-12-19, keyboards without F keys).
_uf2 = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
assert "{actMenu, \"Open / close menu\", \"\", 'B'}," in (ROOT / "menu/keys_core.h").read_text(encoding="utf-8") and "Default B, for keyboards without F keys" in _uf2
# typing (text edit, name dialog, searches) is handled before the open key is looked at
_ok = menu_raw.index("void onKey(DWORD vk,")



assert "**F4** or **B**" in (ROOT / "README.md").read_text(encoding="utf-8")
print("second open key B checks PASS")

# ---- 2026-12-19: rows confirmed in game on VODKA leave Labs ------------------------------------------------------
for row in ('onOff("Zero damage (all 19 damage types)"', 'onOff("Full damage proofs"',
            'oneOf("NPC melee damage"', 'onOff("Freecam"', 'onOff("Ghost observer"'):
    assert plain(row, menu), row
assert menu.count("Confirmed in game 2026-12-19 (VODKA).") >= 5
slow = menu[menu.index("void tickLabsSlow() {"):]
slow = slow[:slow.index("if (!g_labsEnabled) return;")]
for call in ("labsApplyProofs(me());", "moreSetZeroDamage(true);", "PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER("):
    assert call in slow, f"{call} must run with Labs OFF too"
labs_off = menu[menu.index("void setLabsEnabled(bool on) {"):menu.index("void buildLabsPage() {")]
assert "labsRestoreProofs();" not in labs_off and "g_labs.proofs = proofs;" in labs_off, "Labs OFF keeps the confirmed proofs"
assert "g_more.zeroDamage = zeroDamage;" in more and "g_more.aiMelee = aiMelee;" in more
r20off = menu[menu.index("void round20LabsOff() {"):menu.index("std::string bodyShapeState() {")]
assert "freecamStop(" not in r20off and "ghostSet(false)" not in r20off, "freecam and ghost stay on with Labs OFF"
for log in ('"VINCO: zero damage ON:', '"VINCO: full damage proofs ON:', '"VINCO: NPC melee damage "'):
    assert log in menu, log
assert 'lab(oneOf("Weapon damage", &g_more.weaponMult' in menu and "the same pistol bullet took 9 health, and 42 with x5" in menu
print("vodka confirmed rows checks PASS")

# ---- 2026-12-19: game state (pause flags), weather widget, density getters, field of view, map click teleport ----
gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
asm = (ROOT / "menu/fov_stub.asm").read_text(encoding="utf-8")
cm = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")


assert '#include "game_state.inc"' in menu and "    vhgs::tick();\n    vhgs::sceneTick();\n" in menu and "\n    if (!g_cleanMode && !take) vhgs::drawWidget();\n" in menu
# only build 1.0.2.1, SEH-guarded reads, no VirtualQuery in the widget / screen path
assert "vhcompat::known()" in gs and "__try {" in gs and "VirtualQuery(" not in gs
assert "if (now - g_screenAt < 250) return g_screen;" in gs and "if (now - g_wtAt < 1000) return;" in gs




# the widget hides over game screens and the menu; the temperature is called an estimate in the row text
assert "if (!inGame() || g_open || screen() || g_widgetsHidden || !playing()) return;" in gs
# 2026-12-19: widget in game / in the menu / both; in the corner; on Home; density through natives where VODKA holds the getter
assert '{"Off", "In game", "In the menu", "Both"}' in menu and 'oneOf("Widget position", &vhgs::g_widgetPos' in menu
# 2026-12-24: where every widget stands by itself is said in one place (widget_layout.h, widget_spots.inc), the weather's corner too
assert '"Top left", "Bottom right", "Bottom left", "By itself"}' in menu and "standAt(0, kWeatherW * widgetScale(0), kWeatherH * widgetScale(0), x, y);" in gs
assert "if (page == MAIN) y += vhgs::drawMenuCard(x, y, w);" in (ROOT / "menu/redesign_view.inc").read_text(encoding="utf-8") and "if (!inMenu()) return 0.f;" in gs

assert "The game has no temperature: it is an estimate" in menu
# code patches only after checking the exact bytes; FOV jump written with one 16-byte compare-exchange


assert 'extern "C" float vhFovFilter(float fov, void* frame)' in gs and "g_fovRecent" in gs
# the stub keeps flags, volatile integer registers and xmm1-xmm5, then does the game's own store
for part in ("pushfq", "popfq", "and rsp, -16", "movdqu xmmword ptr [rsp+160], xmm5", "call vhFovFilter",
             "vmovss dword ptr [rcx+50h], xmm0", "jmp qword ptr [vhFovReturn]"):
    assert part in asm, part
# new code-changing rows are Lab rows, Labs OFF undoes them
for row in ('lab(oneOf("Parked cars", &vhgs::g_densPick[1]', 'lab(oneOf("Scenario people", &vhgs::g_densPick[0]',
            'oneOf("Field of view (game camera)", &vhgs::g_fovPick'):
    assert plain(row, menu), row
assert "vhgs::labsOff();" in menu and "densityUnpatch(i);" in gs
assert plain('oneOf("Weather widget", &vhgs::g_widget', menu) and plain('onOff("Teleport on map click", &vhgs::g_mapClickTp', menu)
assert "if (!running || screen() || g_open) return;" in gs, "map click teleport waits until the map is closed"
# credits for the method
assert '"VI-FirstPerson - erfet; gta6-fov-wheel - ChuangHoward902"' in _credits
assert "[VI-FirstPerson](https://github.com/erfet/VI-FirstPerson)" in (ROOT / "CREDITS.md").read_text(encoding="utf-8")
print("game state checks PASS")

# 2026-12-19: Spawn and get in (vehicles that are hard to enter on foot); Lua spawns never seat anyone
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
_up = (ROOT / "menu/platform_pages.inc").read_text(encoding="utf-8")
assert "void seatIfAsked(const Vehicle& v, const char* what)" in _m and "PED::SET_PED_INTO_VEHICLE(me(), v, -1);" in _m
assert "g_seatInSpawn = false;  // the spawn failed or was refused" in _m
assert "else if (it->arg == 3) spawnAndGetIn([&] { spawnLibraryRecord(page, recordIndex); });" in _m
assert plain('buttonFor("Spawn selected vehicle and get in"', _m) and "seatIfAsked(created, m.name.c_str());" in _m
assert "seatIfAsked(v, c.name.c_str());" in _up and _up.count("seatIfAsked") == 1
assert '"SPAWN + GET IN"' in (ROOT / "menu/catalogue_view.inc").read_text(encoding="utf-8")
assert 'btn("+ GET IN", 5' in (ROOT / "menu/redesign_view.inc").read_text(encoding="utf-8")
print("spawn and get in checks PASS")

# 2026-12-19: the weather list reads itself once per game start; one log write, names through a hash map
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
assert "void tickWeatherListAtStart()" in _gs and "if (now - since < 10000) return;" in _gs and "tickWeatherListAtStart())" in _gs
assert "g_guessByHash.find(hash)" in _m and "joaat(guess.c_str()) == hash" not in _m
assert "lines += \"\\n    explorer weather \"" in _m and _m.count("explorer weather ") == 1
print("weather list at start checks PASS")

# 2026-12-19: Riot crowd - more people (and cars) while Riot is on, through per-frame natives
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")


assert 'RD_ROW(PEOPLE_P, "Crowd (riot and war)", "Crowd (riot and war)", "")' in (ROOT / "menu/redesign_layout.inc").read_text(encoding="utf-8")
print("riot crowd checks PASS")

# 2026-12-19: shelling in salvos where the fighting is, logged; bigger war; never near you or your car
_r = (ROOT / "menu/riot.inc").read_text(encoding="utf-8")
assert "const WarShells kWarShells[] = {{0, 0, 0, 0}, {10000, 18000, 1, 2}" in _r and "kWarShells[std::clamp(g_warShells, 0, 4)]" in _r
assert "if (distanceBetween(spot, at) < 20.f) return true;" in _r and "e == mine || e == g_warLastCar" in _r and "distanceBetween(there, at) > 20.f" in _r
assert "shelling: %d salvos, %d impacts, %d cars" in _r and "const int kWarSizes[] = {10, 20, 32, 48, 60};" in _r
assert "kWarSizes[std::clamp(g_warSize, 0, 3)]" not in _r and "constexpr std::size_t kWarMostFighters = 100;" in _r
assert "if (g_fighters.size() >= kWarMostFighters) return;" in _r and "g_troopsLeaving.push_back(t.ped);" in _r and "tickPendingTroop() {\n    tickLeavingTroops();" in _r
print("war chaos checks PASS")

# 2026-12-19: tag 2 is the Molotov in 1.0.2.1 - real explosions use 0 (grenade), 26, 38, 40
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
_r = (ROOT / "menu/riot.inc").read_text(encoding="utf-8")

assert "FIRE::ADD_EXPLOSION(hit, shellTag(), 1.0f, TRUE, FALSE, 0.8f);" in _r and "kExpTankShell = 40" in _r
print("explosion tag checks PASS")

# 2026-12-19: speedometer gauge and cruise control (no invented rev/gear natives; keys left to the Lua mod while it runs)
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
assert "void drawSpeedo(bool shown, bool preview)" in _gs and "VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v)" in _gs and "RPM" not in _gs.upper().replace("REVS", "")

assert "vhgs::drawSpeedo(g_wish.screen.dial, false);" in _m and plain('onOff("Cruise control keys", &vhgs::g_cruiseKeys)', _m)

_lua = (ROOT / "mods-builtin/scripts/better-life/parts/cruise-control/main.lua").read_text(encoding="utf-8")
assert "vh.speedometer_cruise()" in _lua and "local function aside()" in _lua
assert "drawCruise(cx, cy + 0.031f, 0.0165f, 0.0095f, tex, true);  // under the speed, inside the dial" in _gs
# what the cruise control says is seen in every look, on foot and after the menu closes (cruise_core.h, cruisetest)
assert "g_cruise.tick(GetTickCount64(), g_open);" in _gs and "g_cruise.tell(what, off, GetTickCount64(), g_open);" in _gs
assert "vhcruise::pillPlace({shown, simple, rides, drives}, g_cruise.on, says)" in _gs and "if (pill == vhcruise::Pill::alone) {" in _gs
assert "} else if (pill == vhcruise::Pill::line && says) {" in _gs and _gs.count("vhcruise::holdsText(") == 2 and '"CRUISE %' not in _gs
assert _gs.index("if (pill == vhcruise::Pill::alone) {") < _gs.index("if (!here || !shown) return;"), "the pill alone does not go with the dial"
# the density getters: our value follows the game's for ever (M3.state.h, screentest)
assert "g_dens[i].follow(vinco::image::copyOut, g_dens[i].leads() ? kDensityFactors[std::clamp(g_densPick[i], 0, 6)] : 1.f);" in _gs
print("speedometer checks PASS")

# 2026-12-19: the gauge from the anti-aliased atlas, fuel / repair / NOS in it, cruise messages in the widget only
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")


assert 'createTexture("VINCO_Speedo.png")' in _gs and "vhspeedo::kFuel" in _gs and "vhspeedo::kRepair" in _gs and "vhspeedo::kPanel" in _gs
assert (ROOT / "assets/brand/VINCO_Speedo.png").exists() and (ROOT / "menu/speedo_atlas.h").exists()

if (ROOT / "tools/export_public_repo.py").exists():  # maintainer-only, not in the public repository
    assert "assets/brand/VINCO_Speedo.png" in (ROOT / "tools/export_public_repo.py").read_text(encoding="utf-8")
print("speedometer atlas checks PASS")

# 2026-12-19: the weather panel tile has the widget's aspect (round corners, not ellipses); the card names the weather
# that dominates, so the symbol and the name never disagree
import re as _re
_h = (ROOT / "menu/speedo_atlas.h").read_text(encoding="utf-8")
_pw, _ph = map(int, _re.search(r"kPanel\[4\] = \{\d+, \d+, (\d+), (\d+)\}", _h).groups())
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
_ww, _wh = map(float, _re.search(r"constexpr float kWeatherW = ([0-9.]+)f, kWeatherH = ([0-9.]+)f;", _gs).groups())
assert abs(_pw / _ph - _ww * 16 / 9 / _wh) < 0.03, ("weather panel aspect", _pw / _ph, _ww * 16 / 9 / _wh)
assert "t.sky = nextRules ? nextName : prevName;" in _gs and "Sky shown = nextRules ? nextSky : prevSky;" in _gs and "t.icon = skyIcon(shown, night);" in _gs
print("weather widget checks PASS")

# 2026-12-19: session stats on Home (kept in VINCO_Stats.ini, the card says to keep it), day of week, radio key
_ss = (ROOT / "menu/session_stats.inc").read_text(encoding="utf-8")
assert 'menuFile(L"VINCO_Stats.ini")' in _ss and "Keep this file when you update" in _ss
assert "d > 350.0" in _ss and "g_lastCash = -1;" in _ss, "teleports and loads must not count"
assert "VirtualQuery(" not in _ss
_rv = (ROOT / "menu/redesign_view.inc").read_text(encoding="utf-8")
assert "if (page == MAIN) y += vhstats::drawHomeCard(x, y, w);" in _rv
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
assert "CLOCK::GET_CLOCK_DAY_OF_WEEK()" in _gs and "if (dow >= 0 && dow < 7)" in _gs
assert "if (!g_radioKey || !g_labsEnabled || g_open) return;" in _gs
assert "if (!g_noScreenEffects || g_visionMode || g_labs.nightVision || g_rain) return;" in menu
assert plain('onOff("Vignette and screen effects off"', menu)
print("session stats checks PASS")

# 2026-12-19: trip computer, navigation widget, sun shower, arrange widgets
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
assert "const bool down = keyDown(VK_NUMPAD3);" in _gs and "now - g_trip.downAt > 1000" in _gs, "NUM 3 steps, held resets"
assert "} else if (hint && g_tripOn) {" in _gs, "the trip value only when the cruise control has nothing to say"
assert "g_nav.on && !g_nav.haveRoute && now - g_nav.setAt < 8000 ? 150 : 300" in _gs and "headingDeg(v) : CAM::GET_GAMEPLAY_CAM_ROT(2).z" in _gs, "route reads stay rare; the arrow from the car's nose"
assert "waypoint && readWaypointPlace(&g_nav.dest)" in _gs and "HUD::IS_WAYPOINT_ACTIVE() != FALSE" in _gs
# 2026-12-20: the banner hides on arrival and stays hidden until a new waypoint (or one set again after removal)
assert "if (g_nav.straight < kNavArrive) {" in _gs and "vinco::mapDistance(g_navArrivedAt, g_nav.dest) <= 5.f" in _gs
assert "if (!waypoint) g_navArrived = false;" in _gs
assert "Minimap layout (test)" not in menu and "kRadarConfigTypeNative" not in menu
assert "void rimText(" in _gs and "const float glass = 0.62f + 0.28f * light;" in _gs, "navigation: glass denser by day, rimmed text"
assert "VirtualQuery(" not in _gs.split("// ---- Navigation banner")[1].split("// The same card in the menu")[0]
assert '{"shower_clear", SUNSHOWER}' in (ROOT / "menu" / "sky_kinds.h").read_text(encoding="utf-8") and "shown = SUNSHOWER;" in _gs
assert 'menuFile(L"VINCO_Widgets.ini")' in _gs and "void moveWidget(int i, float x, float y)" in _gs
_sa = (ROOT / "menu/speedo_atlas.h").read_text(encoding="utf-8")
assert "constexpr int kHead = " in _sa and "kHeadAt[72][2]" in _sa and "kIconAt[9][2]" in _sa and "constexpr int kCap[4]" in _sa
assert "if (g_arrange) return vhgs::drawArrange(g_arrangeHot, g_arrangeHeld, g_arrangeEditHeld >= 0 ? g_arrangeEditHeld : g_arrangeEditHot);" in menu
assert "arrangeEnd(false)" in menu
assert 'buttonFor("Arrange widgets on the screen", [] { arrangeStart(); })' in menu
print("trip, navigation and arrange checks PASS")

# 2026-12-20: units like the game, also for the Lua mods
assert "MISC::SHOULD_USE_METRIC_MEASUREMENTS()" in _gs and "if (g_tempF) snprintf(temp" in _gs

for _m in ("better-life/parts/cruise-control/main", "speed-records/main", "courier/main", "taxi/main", "better-life/parts/home/main"):
    _src = (ROOT / "mods-builtin/scripts" / (_m + ".lua")).read_text(encoding="utf-8")
    assert "km/h" not in _src and 'vh.units() == "imperial"' in _src, _m
print("units checks PASS")

# 2026-12-20: the waypoint's own route from the game's GPS slots (fixed read path, few points, twice a second)
assert "constexpr uint64_t kRvaGpsSlots = 0x07BC7E88;" in _gs and "kGpsSlotSize = 0x2FB90" in _gs and "kGpsReadPoints = kRoutePts" in _gs and "constexpr int kRoutePts = 256;" in _gs
assert "read = readGpsRoute()" in _gs and "read && g_nav.length >= g_nav.straight * 0.8f" in _gs, "a GPS length only when plausible"
assert "void trackRoute(const Vector3& p)" in _gs and "1.f - std::exp(-dt * 9.f)" in _gs, "the arrow every frame, eased by time"
assert "g_nav.slowAt = now + 150;" in _gs, "a new waypoint is read at once"
assert "kNavW = 0.235f, kNavH = 0.066f" in _gs and "standAt(2, " in _gs, "smaller (2026-12-20), and where widget_layout.h has it (2026-12-24)"
assert "VirtualQuery(" not in _gs
print("gps route checks PASS")

# 2026-12-20: widget sizes (menu rows and + / - while arranging), drawn through the scaling helpers
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
for _f in ("void drawWeatherBody() {", "void drawSpeedo(bool shown, bool preview) {", "void drawNav(bool, bool preview) {"):
    _b = _gs[_gs.index(_f):]; _b = _b[:_b.index("\n}\n")]
    assert "vhtheme::" not in _b and "draw::image(" not in _b and "WidgetScale scaled(" in _b, _f
assert "vhplaces::fileText(placesNow())" in _gs and "60 + 10 * sizeOf(i)" in _gs  # the lines themselves: tests/widgetfiletest.cpp
# 2026-12-21: size, opacity and design are set on the widget itself (arrange screen, click), no longer in the menu
assert "kWidgetSizes" not in menu and "vhgs::editSlide(g_arrangeEditHeld, mx)" in menu and "vhgs::editClick(g_arrangeEditHot)" in menu
assert "D_GAME_DARK, D_GAME_LIGHT, D_CLEAR" in _gs
assert "vhgs::resizeWidget(target, 1)" in menu
print("widget size checks PASS")

# 2026-12-20: no VirtualQuery-based reads in the navigation poll or the weather list (they held the game 50 ms / 864 ms)
_navread = _gs[_gs.index("// ---- The game's GPS route"):_gs.index("void trackRoute(")]
assert "copyGameMemory(" not in _navread.replace("copyGameMemory's", "") and "vhgaragegame::sehCopyBytes" in _navread
_wl = menu[menu.index("std::string readGameWeatherList() {"):menu.index("// ---- Story status")]
assert "readGame(" not in _wl.replace("readGame(base +", "") and "vhgaragegame::sehCopyBytes" in _wl
assert 'VH_PERF_CALL("gs.nav", tickNav())' in _gs
print("stutter fix checks PASS")

# 2026-12-20: tester tools, clean mode, car extras, saved people
_up = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
_run = (ROOT / "menu" / "run.inc").read_text(encoding="utf-8")
assert "0xF5B05E48C919637Eull" in _up and "void tickSaveWarning()" in _up and 'VH_PERF_CALL("up.tickSaveWarning", tickSaveWarning());' in _up

assert 'confirmed(buttonFor("Quit game", [] { quitGame(); })' in menu


assert "constexpr int kWidgets = 20;" in _gs and '"Story meters"' in _gs and "0x90E741FD01D39097ull" in _gs and "0xDBC5FD94E329B1B7ull" in _gs
assert 'oneOf("Story meters widget", &vhgs::g_meters' in menu and "vhgs::drawMeters(false);" in menu

assert "Sun and showers" in _gs and "MISC::GET_RAIN_LEVEL()" in _gs
print("upstream ideas checks PASS")

# 2026-12-26: two more looks of the navigation and the trip computer as a widget of its own: no value twice, none of them on a card
_bare = (ROOT / "menu" / "bare_looks.inc").read_text(encoding="utf-8")
_tw = (ROOT / "menu" / "trip_widget.inc").read_text(encoding="utf-8")
assert "} else if (hint && g_tripOn && !homes().tripInDial) {" in _gs and _gs.index("!homes().tripInDial) {") < _gs.index("} else if (hint && g_tripOn) {")
assert "int g_navLook = vhlayout::NAV_BANNER;" in _gs and "int g_tripWidget = 0;" in _gs  # as they come: the banner, and no trip computer
assert 'oneOf("Navigation look", &vhgs::g_navLook, {"Banner", "Bar", "Card"}' in menu and 'oneOf("Trip computer widget", &vhgs::g_tripWidget, {"Off", "Small", "Large"}' in menu
assert not re.search(r"\b(wCard|wGlass|moreCard)\(", _bare + _tw)
assert "wheelNow()" in _tw and "seatedNow()" in _tw  # as a passenger none of it
assert "drawTrip(false);" in (ROOT / "menu" / "hud_widgets.inc").read_text(encoding="utf-8")
print("navigation looks and trip computer checks PASS")

# 2026-12-20: route arrows - a built-in Lua mod on three new host calls (route, world to screen, shapes)

assert "g_luaShapes.clear(), g_luaArrows.clear(), vhhung::g_hung.clear(), g_luaOver = {};" in _up and "const bool show = !g_open && !vhgs::screen() && vhgs::playing()" in _up and "if (g_luaShapes.empty() || !show) return;" in _up and "g_luaShapes.size() < 400" in _up
assert "drawLuaShapes();" in menu and "GET_SCREEN_COORD_FROM_WORLD_COORD(at, across.cell(), down.cell())" in _gs
assert "Out<float> across, down;" in _gs and "g_routeWantedAt" in _gs and "std::fabs(z - mid.z) < 4.f" in (ROOT / "menu/route_path.h").read_text(encoding="utf-8")
_ra = ROOT / "mods-builtin" / "scripts" / "better-life"
_man = (_ra / "manifest.ini").read_text(encoding="utf-8"); _src = (_ra / "parts/route-arrows/main.lua").read_text(encoding="utf-8")
for _f in (ROOT / "mods-builtin").rglob("*.lua"):  # the third value is a kind of flight, not metres (2026-12-21)
    if _f.name == "test.lua": continue  # names the native, does not call it
    for _l in _f.read_text(encoding="utf-8").splitlines():
        if '"TASK::TASK_FLEE_PED",' in _l and "assert" not in _l:
            assert ", 0, 0)" in _l.split('"TASK::TASK_FLEE_PED",')[1], f"{_f}: {_l}"
assert "default = off" in _man and "id = better-life" in _man and "author = VINCØ" in _man
assert "vh.gps_route(" in _src and "vh.world_to_screen(" in _src and "shown >= 25" in _src and "repeat" not in _src and "vh.draw_arrow3d(" in _src
print("route arrows checks PASS")

# 2026-12-20: a guide step can be confirmed (NUM .), only with the menu closed, once per press
assert "constexpr int kGuideNextKey = VK_DECIMAL;" in _up and "const bool pressed = down && !g_keyWasDown;" in _up and "!g_open && keyHeld(kGuideNextKey)" in _up
assert '"  -  NUM . next"' in (ROOT / "menu" / "guide_card.inc").read_text(encoding="utf-8")
print("guide skip checks PASS")

# 2026-12-20: 3D route arrows - filled polygons; our projection checked against the game's

assert "vinco::draw::polygon(" in _up and "calibrate(raw, Vector3{" in _up and "if (z < 0.5f) return false;" in _up

print("3D route arrows checks PASS")

# 2026-12-20: camera rotations are radians in this build; the arrows fall back to the game's projection when ours disagrees
assert "const float k = g_rotUnits == 1 ? 0.0174533f : 1.f;" in _up and "const auto on = z > 0.5f ? vhgs::screenPlace(w) : vinco::ScreenPlace{};" in _up
assert "GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f)" in (ROOT / "menu" / "game_state.inc").read_text(encoding="utf-8")
print("arrow projection fix checks PASS")

# 0.8.1: mod pages with real switches, sections and sliders; arrows taller, steadier (slow calibration, camera lead)


assert "index != LUA_P;" in (ROOT / "menu/menu.cpp").read_text(encoding="utf-8"), "mod page rows are never saved by the menu"
assert "g_rx += (rx - g_rx) * 0.02f" in _up and "std::clamp(a.height, 0.f, 4.f)" in _up and "Cam camNow(int lead = 0, Cam* rawCam = nullptr)" in _up
_ra = (ROOT / "mods-builtin/scripts/better-life/parts/route-arrows/main.lua").read_text(encoding="utf-8")
assert "cfg.heightPct = 250" in _ra and 'section("Steadiness (in testing)")' in _ra
print("mod page and arrow steadiness checks PASS")

# 0.8.1: the wiki, the feature specs, the release gate and the CI workflow
assert (ROOT / "specs/features.toml").exists() and (ROOT / "tools/build_wiki.py").exists() and (ROOT / "tools/release_gate.py").exists()
assert (ROOT / ".github/workflows/build.yml").exists() and "release_gate.py" in (ROOT / "tools/make_release.py").read_text(encoding="utf-8")
assert "[vehicle.repair]" in (ROOT / "specs/features.toml").read_text(encoding="utf-8")
print("wiki and release gate checks PASS")

# 0.8.2-0.8.5 (ROADMAP.md P0 stability, P1 UI, features and Lua)
_up = (ROOT / "menu/platform_pages.inc").read_text(encoding="utf-8")
_view = (ROOT / "menu/redesign_view.inc").read_text(encoding="utf-8")
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")


assert "VirtualQuery" not in _lh, "live reload reads file dates only"
assert (ROOT / "menu/compat.h").exists() and "vhcompat::known()" in menu and "getGameVersion() != vhwallet::kGameBuild" not in menu
assert '#include "used_natives.inc"' in _up and "Show the last crash report" in _up, "native report, crash row"
# a profile, an import, and the way back from both, in the real menu: tests/settingsstarttest.cpp
_put = menu[menu.index("PutBack restoreFrom(const std::filesystem::path& path, const std::string& what, const char* snapshot) {"):]
_put = _put[:_put.index("\n}\n")]
assert 'L"VINCO_Profile_" + std::to_wstring(std::clamp(g_profile, 0, 2) + 1)' in menu and '"before-profile"); }' in menu, "three profiles, each with a snapshot before"
assert _put.index("if (values.empty()) return") < _put.index("if (snapshot) snapshotSettings(snapshot);") < _put.index("tickRestoreSettings();"), "the copy of all rows is kept before the first one changes"
assert "VINCO_Recent.ini" in _view and "g_rdRecent.size() > 8" in _view, "history kept across starts"
assert '#include "feature_specs.inc"' in _view and "rdMaturity(" in _view and "kRdSpecs" in _view, "specs in the context panel, search by id"
assert 'leaf.testing || d.find("n testing")' in _view and "i.testing = true;" in (ROOT / "menu/forward/K4.pages.inc").read_text(encoding="utf-8"), "goods and part rows are in testing in every language"
assert "g_widgetsHidden" in _gs and _gs.count("g_widgetsHidden") >= 5, "one switch hides every widget"
# 2026-12-21: no widget before the player really plays, the dial only in the seat
assert _gs.count("g_widgetsHidden || !playing()") == 4 and "drives = !preview && v.valid() && seatedNow();" in _gs, "widgets wait for the player"
assert "if (moved < 1.f) return false;" in _gs and "s.camSeen && !cam" in _gs, "the player has to move; an unanswered camera native hides nothing"
assert "permissions = " in (ROOT / "mods-builtin/scripts/better-life/manifest.ini").read_text(encoding="utf-8")
assert "Host::changed()" in _lh and "g_luaLive" in _up and "Reload this mod" in _up, "Lua manager"
assert "bool g_luaLive = false;" in _up and "bool g_padMenu = false;" in menu, "author and pad switches are off by default"
assert (ROOT / "specs/research.toml").exists() and (ROOT / "specs/runtime.toml").exists()
print("0.8.2-0.8.5 checks PASS")

# 0.9.0 (ROADMAP.md P2): update check opt-in and read-only, rollback, diagnostic centre, beta programme
_up = (ROOT / "menu/platform_pages.inc").read_text(encoding="utf-8")
assert "bool g_atStart = false, g_beta = false;" in _up, "the update check and the beta channel are off by default"

for banned in ("URLDownloadToFile", "WinHttpWriteData", "CreateProcess", "ShellExecuteW(nullptr, L\"open\", url"):
    assert banned not in _up, f"the update check never downloads, uploads or starts anything ({banned})"
for _file in sorted((ROOT / "hook").glob("*.*")):
    assert not re.search(r"winhttp|wininet|winsock|ws2_32|urlmon", _file.read_text(encoding="utf-8"), re.I), f"VINCOHook.dll has no network code: {_file.name}"
# 2026-12-25: the test reports are the second place with network code, and the only one that uploads (menu/test_reports_run.h). Since 2026-12-27
# they have their address; the README, the ROADMAP, docs/BETA.md and the privacy notice name them, and a build without a release time sends nothing.
_net = {f.relative_to(ROOT).as_posix() for d in ("menu", "hook", "sdk") for f in (ROOT / d).rglob("*") if f.suffix in (".h", ".inc", ".cpp") and re.search(r"\bWinHttp[A-Z]\w+\(|WSAStartup|InternetOpen", f.read_text(encoding="utf-8", errors="replace"))}
assert _net == {"menu/platform_pages.inc", "menu/test_reports_run.h"}, f"network code only for the update check and the test reports: {_net}"
_rep = {n: (ROOT / "menu" / n).read_text(encoding="utf-8") for n in ("test_reports.h", "test_reports_run.h", "test_reports.inc", "test_reports_page.inc", "launch_reports.h")}
assert 'inline constexpr char kAddress[] = "https://vinco-test-reports.vinco-modding.workers.dev";' in _rep["test_reports.h"], "the reports go to the project's own server and nowhere else"
assert "WINHTTP_DISABLE_REDIRECTS" in _rep["test_reports_run.h"] and "if (!begun_ || !on()) return;" in _rep["test_reports_run.h"], "a report goes to one address, and only with a yes"
assert _rep["test_reports_page.inc"].count("confirmed(") == 1 and "index != REPORTS_P" in menu, "the switch of the test reports asks, which keeps mods and row keys out, and the answer is in no settings file"
assert not any("vhreports" in f.read_text(encoding="utf-8", errors="replace") for f in (ROOT / "menu/lua").rglob("*.*")), "the Lua side knows nothing of the test reports"
assert 'real.log("better life: " .. text)' in (ROOT / "mods-builtin/scripts/better-life/main.lua").read_text(encoding="utf-8") and '"better life: "' in (ROOT / "menu/fault_report.h").read_text(encoding="utf-8"), "the fault reports know Better Life's errors by the words before them (errorInLog)"
_mail = {m for d in ("menu", "hook", "sdk", "server") for f in (ROOT / d).rglob("*") if f.suffix in (".h", ".inc", ".cpp", ".mjs", ".md", ".jsonc") for m in re.findall(r"[\w.+-]+@[\w-]+\.[a-z]{2,}", f.read_text(encoding="utf-8", errors="replace"))}
_contact = "info.vinco@" + "gmx.de"
assert _mail <= {_contact} and "".join(_rep.values()).count(_contact) == 1, f"one mail address, the project's own, in one place of the menu: {_mail}"
_readme = (ROOT / "README.md").read_text(encoding="utf-8")
assert "Two network accesses, both only if you want them." in _readme and "docs/PRIVACY.md" in _readme and "no telemetry" not in _readme, "the README names both network accesses"
_notices = [(ROOT / "docs" / f"PRIVACY{l}.md").read_text(encoding="utf-8") for l in ("", ".de", ".es")]
assert all(_contact in n and "48" in n and "180" in n and "Cloudflare" in n for n in _notices), "the privacy notice says in each language who, where and how long"
# Who is responsible is filled in by the author. With an address for the reports nothing may be left open there.
assert not any("[[" in n for n in _notices), "the privacy notice still has open places"
assert 'restoreFrom(menuFile(L"VINCO_Import.ini"), "Import", "before-import")' in menu, "an import keeps a copy of all rows first"
_reset = menu[menu.index("void resetAllValues() {"):]
assert _reset.index('snapshotSettings("before-reset");') < _reset.index("applyValue("), "so does the reset, which asks first and has no row key"
assert "void undoSettings()" in menu and 'menuFile(L"VINCO_Backups")' in menu
assert "void buildDiagPage()" in _up and "Copy the diagnostic report" in _up and "VirtualQuery" not in _up[_up.index("void buildDiagPage()"):_up.index("void tickPlatform()")]
assert (ROOT / "tools/install-vinco.ps1").exists() and "-Rollback" in (ROOT / "tools/install-vinco.ps1").read_text(encoding="utf-8")
assert "install-vinco.ps1" in (ROOT / "tools/make_release.py").read_text(encoding="utf-8")
assert (ROOT / "docs/BETA.md").exists() and (ROOT / ".github/ISSUE_TEMPLATE/beta_report.yml").exists() and (ROOT / "tools/publish_wiki.py").exists()
assert "kVersion[] = VINCO_RELEASE_TEXT;" in (ROOT / "menu/compat.h").read_text(encoding="utf-8") and re.search(r"^project\(VINCO VERSION \d+\.\d+\.\d+ ", cmake, re.M), "one version, in CMakeLists.txt"
print("0.9.0 checks PASS")

# 2026-12-20: tester tools, saved people, car extras, clean recording mode
_tt = (ROOT / "menu" / "tester_tools.inc").read_text(encoding="utf-8")
assert '#include "tester_tools.inc"' in _platform_raw and "vhtest::tick()" in _platform_raw
assert 'menuFile(L"VINCO_TestResults.ini")' in _tt and "VINCO-Test-%04u" in _tt and "copyToClipboard(text)" in _tt
assert "WinHttp" not in _tt and "ShellExecute" not in _tt, "the test report never goes to the network"
assert '"<game folder>"' in _tt and '"<user folder>"' in _tt and '"<user>"' in _tt, "paths and the user name are replaced"
assert "(16 << 20)" in _tt and "std::regex" in _tt and "line.find(kRules[k].needle)" in _tt, "one bounded read, cheap filter first"
assert 'm == "Stable" || m == "Known gap"' in _tt, "only rows not confirmed yet"
assert "index != TEST_P" in menu, "the test list's choices are not saved settings"
assert 'RD_OPEN("Test list for testers", TEST_P)' in layout
assert "if (g_cleanMode || take || vhgs::pageOver()) return vhphoneui::frame(), vhpanels::frame();" in menu, "clean mode, or a page of ours over everything: nothing else of ours on the screen, the questions still end"
assert "if (g_cleanMode) return;" in (ROOT / "menu" / "notes_queue.inc").read_text(encoding="utf-8"), "clean mode: no notification either"
assert "if (g_cleanMode || vhgs::rideNoNotes() || (g_notes.idle() && !s.talk && s.theirs.text.empty())) return;" in (ROOT / "menu" / "notes.inc").read_text(encoding="utf-8")
assert "if (item.onOff.at == &g_cleanMode) return false;" in menu, "clean mode never comes back at start"
assert "VEHICLE::SET_VEHICLE_ALARM(v, FALSE);" in menu and "nextAlarm = now + 250;" in menu
assert "GET_PED_IN_VEHICLE_SEAT(v, -1) != me()" in menu and "nextJump = now + 1000;" in menu
assert 'menuFile(L"VINCO_People.txt")' in menu and "g_savedPeople.size() >= 200" in menu
assert "aimablePerson(p)" in menu and "p == otherCharacter()" in menu, "never the player or the other character"
assert '"Spawn the last one again"' in menu and "g_lastSpawnGotIn = g_seatInSpawn" in menu
assert '"Update it with the car I\'m in"' in _platform_raw and '"Spawn it and get in"' in _platform_raw
# 2026-12-21: the menu look (Classic / Studio) and the vehicle workshop studio.
_theme = (ROOT / "menu" / "theme.h").read_text(encoding="utf-8")
_studio = (ROOT / "menu" / "vehicle_studio.inc").read_text(encoding="utf-8")
_rdv = (ROOT / "menu" / "redesign_view.inc").read_text(encoding="utf-8")
_hub = (ROOT / "menu" / "hub_ui.h").read_text(encoding="utf-8")
assert "static int l = CLASSIC;" in _theme, "what is drawn without a menu (tests, previews) keeps the first look"
assert "vhtheme::look() = vhtheme::lookFromFile(look, threeLooks, vhlaunch::setupLook());" in menu, "2026-12-30: the menu starts with Modern, a look the player chose stays"
assert "if (item.oneOf.at == &vhtheme::look()) return false;" in menu, "the look is kept in one file only: an old Classic never comes back from VINCO_Settings.ini"
assert 'oneOf("Menu look", &vhtheme::look(), {"Classic", "Studio", "Modern"}, [](int) { saveTheme(); })' in menu, "live switch, saved at once"
assert '"\\nlook="' in menu and "\\nlooks=3" in menu and 'line.rfind("look=", 0) == 0' in menu, "the look is kept in VINCO_Theme.ini"
assert "if (vhtheme::studio() && px < 12.f)" in _hub, "Studio look: no text under 12 px"
assert "kRowH = s ? 44.f : 38.f;" in _rdv and "rdv::applyLook();" in _rdv, "row sizes follow the look, Classic keeps 38 px"
assert "const bool brief = vhtheme::studio() && !g_labsEnabled;" in _rdv, "Studio: technical notes only with Labs on"
assert 'buttonFor("Open the workshop studio", [] { vstudio::open(); })' in menu, "the studio is a row of the Vehicle Workshop page"
assert 'buttonFor("Show the part fitted in this category"' in menu and 'buttonFor("Remove the parts I fitted"' in menu, "the list rows stay"
assert "bool liveMay() { return g_labsEnabled || atPlace(); }" in _studio and "const bool labs = liveMay();" in _studio and "if (labs) segment(lr, \"LIVE\"" in _studio and "if (!liveMay()) return say(\"LIVE is a Lab" in _studio and "if (!liveMay()) g_live = false;" in _studio, "the live view is a Lab switch in the menu; only at a place of the game it needs none"
assert "if (g_camMode != CAM_OFF)" in _studio, "the studio camera never takes Freecam's camera"
assert "if (g_camOn) camStop();" in _studio and "if (!::g_open) g_open = false;" in _studio, "closing the menu or the studio gives the camera back"
assert "0x00000006" in _studio, "the live hole keeps a trace of alpha: the mouse stays on the menu"
assert "VirtualQuery(" not in _studio and "GET_MODEL_DIMENSIONS" not in _studio.split("namespace vstudio")[1], "no memory scans, no unproven signature"
assert "g_try.items.resize(60)" in _studio and "g_try.due = now + 450;" in _studio, "one version per 0.45 s, at most 60"
assert "boostCrashModel(v)" in _studio, "the boost guard of the Workshop holds in the studio"
# 2026-12-22: the shelf design. The shell's chips, undo that brings the part of before back, "As before", the search.
assert 'kChip[4] = {{"VEHICLE", 0}, {"WEAPON", 3}, {"CHARACTER", 4}, {"INSPECT", 2}}' in _studio and '"WARDROBE"' not in _studio, "four studio chips"
assert "void (*g_openWeapon)() = nullptr;" in _studio and "void (*g_openCharacter)(int tab) = nullptr;" in _studio and '+ "coming"' in _studio, "a studio that is not there yet says so"
assert _studio.index("g_try.before = wsItemInSlot(g_try.v, g_try.slot);") < _studio.index("    fitItem(g_try.v, item);\n"), "undo: the slot is read before the fit"
assert _studio.index("g_check.before = wsItemInSlot(v, g_check.slot);") < _studio.index("wsFitVehiclePart(n.items[0], n.name);"), "undo: the slot is read before the fit"
assert "if (!here) g_toggleBefore = g_peek = false;" in _studio and "if (here || g_isBefore || g_backCheck) tickCompare(here);" in _studio, "closing the studio or the menu never leaves the car as before"
assert "bool comparable(const Fit& f) { return f.slot && !f.forced; }" in _studio, "only parts that surely come back are compared"
assert 's == "#20202C" || s == "#1E2127"' in _studio, "the data's grey for decals and upholstery is no colour"


print("2026-12-20 tester tools and extras checks PASS")

# 2026-12-21: rows from the comparison with other menus, row keys, the Mod meters widget (extra_rows.inc, row_keys.inc, mod_meters.inc)
_xr = (ROOT / "menu" / "extra_rows.inc").read_text(encoding="utf-8")
_rk = (ROOT / "menu" / "row_keys.inc").read_text(encoding="utf-8")
_mm = (ROOT / "menu" / "mod_meters.inc").read_text(encoding="utf-8")
_ws = (ROOT / "menu" / "wheel_steps.inc").read_text(encoding="utf-8")
assert "VirtualQuery(" not in _xr + _rk + _mm, "no memory queries in per-frame code"
assert "!leaf->held.reach.empty() || !leaf->held.question.empty()" in _rk, "row keys never run a risky or confirmed row"
assert "std::lock_guard<std::mutex> lock(g_lock);" in _rk and "if (repeat || isModifier(vk)) return false;" in _rk, "onKey only queues"




assert "if (!rows || (!preview && (!g_modMeters || g_status || g_open || screen() || g_widgetsHidden || !playing()))) return;" in _mm, "mod meters: nothing without a mod"
_groups = _up[_up.index("static const Group kGroups[]"):]
_groups = _groups[:_groups.index("std::vector<MenuRow> items;")]
for _d in sorted(x.name for x in (ROOT / "mods-builtin" / "scripts").iterdir() if x.is_dir()):
    assert f'"{_d}"' in _groups, f"MODS > Built-in: {_d} has no group"
# 2026-12-21: wardrobe studio, model inspector, optional 3D preview.
_vs = (ROOT / "menu" / "vehicle_studio.inc").read_text(encoding="utf-8")
_ws = (ROOT / "menu" / "wardrobe_studio.inc").read_text(encoding="utf-8")
_is = (ROOT / "menu" / "inspect_studio.inc").read_text(encoding="utf-8")
_3d = (ROOT / "menu" / "studio3d.inc").read_text(encoding="utf-8")
assert 'buttonFor("Open the model inspector", [] { vstudio::openInspect(0); })' in menu, "the inspector is a row of the logger page"
assert "dresser::wearPiece(" in _ws and "dresser::takeOff(" in _ws and "vh::invoke<void>(0x" not in _ws, "wardrobe studio: dresses only through the dresser"
assert "if (!g_allowLibrarySpawn)" in _is and "if (!g_labsEnabled)" in _is, "inspector: live view needs Labs and the spawning switch"
assert "removeShown();" in _is[_is.index("void camStop()"):_is.index("bool camStart()")], "inspector: the model on show goes with the camera"
assert "tickPending();" in _is[_is.index("void tick()"):], "inspector: a late arrival is still collected"
assert 'if (!::g_open) return release("menu closed");' in _3d, "3D preview: nothing stays with the menu closed"
assert "GetTickCount64() - g_lastDraw > 1500" in _3d, "3D preview: released when no picture is drawn"
# 2026-12-22: the inspector as a wall of pictures with one panel for every library.

assert "g_newPages >= kNewPages" in _is[_is.index("int atlasTexture("):_is.index("bool picture(")], "inspector: only a few new atlas pages a frame"
_sp = _is[_is.index("case H_SPAWN: {"):_is.index("case H_KEY:")]
assert _sp.index("if (c->you)") < _sp.index("spawnLibraryRecord("), "inspector: your own character is never spawned"
_be = _is[_is.index("void becomeIt()"):_is.index("void toWorkshop()")]
assert "if (c->you)" in _be and "if (!g_labsEnabled)" in _be and "g_armedUntil = now + 6000" in _be, "inspector: becoming someone is a Lab and asks twice"
assert "H_BODYBACK: g_live = false; return backToStoryCharacter(false);" in _is, "inspector: the way back to your own character"
assert "if (!g_allowLibrarySpawn)" in _is[_is.index("void toWorkshop()"):_is.index("void showKey()")], "inspector: the workshop hand-over respects the spawning switch"
assert "vs3d::tick();" in _vs and "istudio::tick();" in _vs and "wstudio::tick();" in _vs, "studio screens tick through the workshop studio"
assert "MangoMenu" in (ROOT / "README.md").read_text(encoding="utf-8") and "DeepPockets" in (ROOT / "CREDITS.md").read_text(encoding="utf-8"), "credits for the ported parts"
assert "(30, need.hud, need.gate);" in menu, "the pause menu and the map are drawn while the HUD is hidden"
assert "item.onOff.at == &g_hideGameHud || item.onOff.at == &g_hideGameRadar) return false;" in menu, "hidden game HUD is never restored at start"
# 2026-12-24: out of Labs, for "Standard" (the setup) is without them for everybody; they stay in testing
assert all(f'        onOff("Hide the game\'s {what}"' in menu for what in ("HUD", "minimap")), "both rows work without Labs"
# 2026-12-21: mod panels. A mod may only call what its manifest asks for (a call behind a rare condition is found here, not in game),
# every key and event a guide names exists, and no mod keeps a fixed hotkey beside its key rows.
_need = {"cash": r"vh\.cash_(add|take)", "spawn": r"vh\.(spawn_\w+|give_weapon|add_part|remove_part|delete)\(",
         "natives": r"vh\.(native|throw|weapon|road_near)\(", "menu": r"vh\.(row|widget_look)\("}













assert '#include "guide_card.inc"' in _up and "vhguide::drawCard" in menu, "guide card is drawn"
_wa = (ROOT / "menu" / "wanted_widget.inc").read_text(encoding="utf-8")
assert "g_widgetsHidden || !playing()" in _wa and "GET_WANTED_LEVEL_THRESHOLD" in _wa and '"Wanted widget"' in menu, "wanted widget"
assert "std::set<const bool*> g_rdByMod;" in _view and "if (rdNoCheat(it.onOff.at)) continue;" in _view, "Home: active now lists cheats only"
assert _groups.index('"Showcase"') < _groups.index('"Life"') and _groups.index('"From others"') > _groups.index('"Tools"'), "MODS: showcase first, others last"
_wp = (ROOT / "menu" / "weapon_widget.inc").read_text(encoding="utf-8")
assert "g_widgetsHidden || !playing()" in _wp and "0x29A34B68232D56CB" not in _wp and "vhgs::drawCrosshair();" in menu, "weapon widget only reads"
assert "(!g_hideGameHud || g_gameHudUp)" in _wp and "int g_crosshair = 1;" in _wp, "a crosshair while the game's is hidden"
_vs = (ROOT / "menu" / "vehicle_studio.inc").read_text(encoding="utf-8")
assert "kinds.studio = HIT_STUDIO_OPEN;" in menu and "vstudio::openLast();" in menu, "the studios have a button in the header"
for _f, _i in (("vehicle_studio", 0), ("wardrobe_studio", 1), ("inspect_studio", 2)):
    assert f"studioTabs({_i});" in (ROOT / "menu" / f"{_f}.inc").read_text(encoding="utf-8"), f"{_f}: every studio leads to the others"
# 2026-12-22: the character editor (menu/character_studio.inc).
_cs = (ROOT / "menu" / "character_studio.inc").read_text(encoding="utf-8")
assert menu_raw.index('#include "vehicle_studio.inc"') < menu_raw.index('#include "character_studio.inc"'), "it opens the other studios"
assert 'buttonFor("Open the character editor", [] { cstudio::open(1); })' in menu, "the character editor is a row of the Look tab"
assert "g_labsEnabled) return \"The game's own camera." in _cs and "g_camMode != CAM_OFF" in _cs, "its camera needs Labs and never takes Freecam's"
_b = _cs[_cs.index("void close() {"):]
assert "endHold();" in _b[:80] and "camStop();" in _b[:80], "closing it puts held values back and gives the camera back"
assert "if (g_open && !::g_open) close();" in _cs, "closing the menu closes it"
for _r in ("Become the person you aim at", "Hulk form (Kyle's monster)", "Hulk form: undo", "Back to my character", "Body shape: back to own",
           "Clean player (blood, dirt, wet, sweat)", "Take off the pieces put on here", "Back to your own look"):
    assert f'runRow("{_r}"' in _cs or f'"{_r}"' in _cs, f"character editor: {_r} runs through the menu's row"
    assert f'("{_r}"' in menu, f"character editor: the row {_r} exists"
assert "activateOption(p, i, direction, confirmed);" in _cs and _cs.count("becomeModel(") == 0 and _cs.count("becomeAimed(") == 0, "the rows keep their question and lock"

assert "VirtualQuery(" not in _cs, "no memory scans"
# 2026-12-22: single body values, other people's bodies, the police sight.
_op = (ROOT / "menu" / "other_people.inc").read_text(encoding="utf-8")

assert "if (!g_labsEnabled) return allBack(false);" in _op and "p != otherCharacter()" in _op and "kMost = 8" in _op, "other people: Labs only, never Jason or Lucia, a few at a time"
assert "o.again > 40" in _op and "VirtualQuery(" not in _op and "::GetModel" not in _op, "other people: no tug of war, no scans"
assert "if (!g_labsEnabled) return say(" in _cs[_cs.index("void setHeight(int pick)"):][:200], "the height needs Labs in the editor too"

_wa = (ROOT / "menu" / "wanted_widget.inc").read_text(encoding="utf-8")
assert "if (now - g_ps.at < 500) return;" in _wa and "|| lines > 400) return;" in _wa and "nativeExists(0x7D27C5CF626B8C34ull)" in _wa, "police sight: twice a second, a log with an end, only functions this game has"
assert "VI_RAISE" not in _wa and "SET_" not in _wa, "police sight only reads"
# One strip of chips for all five, and the shell knows the screens that are not drawn through it.
_wp = (ROOT / "menu" / "weapon_studio.inc").read_text(encoding="utf-8")
assert "vstudio::studioTabs(4);" in _cs and "vstudio::studioTabs(3);" in _wp, "every studio shows the same chips"
for _n in ("vstudio::g_openWeapon = []", "vstudio::g_openCharacter = [](int tab)", "vstudio::g_ownScreen = []", "vstudio::g_closeOwnScreens = []",
           "cstudio::g_wardrobeEmbed = wstudio::drawEmbedded;", "cstudio::g_wardrobeInput = wstudio::inputEmbedded;", "cstudio::g_wardrobeAim = wstudio::aimCamera;"):
    assert _n in menu, f"studio shell: {_n} is connected"
assert "if (own == studio) return;\n        g_closeOwnScreens();" in _studio, "a chip closes the screen it leaves, camera included"
print("extra rows checks PASS")

# 2026-12-21: a row's callback may rebuild the page and free the row. It runs from a copy, nothing of the row is used afterwards
# (in game: switching a Lua mod on ended the menu with "script exception").
for _f in ("menu.cpp", "redesign_view.inc", "row_keys.inc"):
    _s = (ROOT / "menu" / _f).read_text(encoding="utf-8")
    assert not re.search(r"(?:onOff|oneOf)\.then\(\*", _s), f"{_f}: run row callbacks with callRow"
_ao = menu_raw[menu_raw.index("void activateOption(int pageIndex, int itemIndex, int direction = 0"):]
_ao = _ao[:_ao.index("\n}\n")].split("callRow(item.onOff.then")[1]
assert "item.caption" not in _ao and "*item.onOff.at ?" not in _ao, "activateOption: the row is not read after its callback"
_sv = menu_raw[menu_raw.index("bool savableItem(const MenuRow& item) {"):]
assert "if (luaModRow(item)) return false;" in _sv[:200], "Lua mod switches are kept in VINCO_LuaMods.ini only"
for _fn in ("void tickRestoreSettings() {", "void resetAllValues() {"):
    _b = menu_raw[menu_raw.index(_fn):]
    _b = _b[:_b.index("\n}\n")]
    assert "rows.size(); ++i" in _b and "for (MenuRow& item :" not in _b, _fn + " goes through the rows by index"
print("row callback lifetime checks PASS")

# Mod library (2026-12-22): MODS > Library is a tab of its own that draws three columns; the two older pages stay and
# come back as tabs with SETTINGS > Menu > Mod library. It runs mods only through the Lua host, like the older pages.
_lib = (ROOT / "menu" / "mod_library.inc").read_text(encoding="utf-8")
_idx = (ROOT / "menu" / "mod_index.h").read_text(encoding="utf-8")
assert menu_raw.count('#include "mod_library.inc"') == 1 and '#include "mod_index.h"' in menu_raw
assert "DIAG_P, TEST_P, MODS_LIBRARY_P, RELEASE_TEST_P" in menu_raw, "the new page is added at the end: no saved page number moves"
assert "{MODS_BUILTIN_P, MODS_P},  // SETTINGS > Menu > Mod library on New: the library's own tab instead (vhmodlib::applyTabs)" in menu_raw
assert 'rdTabBegin(MODS_LIBRARY_P, "MODS", "Library",' in redesign and "vhmodlib::buildPage();" in redesign
assert 'oneOf("Mod library", &vhmodlib::g_mode, {"New", "Classic"}, [](int) { saveTheme(); })' in menu_raw, "live switch, saved at once"
assert 'oneOf("Menu skin", &vhtheme::skin(), {"Standard", "Slate"}, [](int) { saveTheme(); })' in menu_raw, "live switch, saved at once"
assert '"\\nskin="' in menu_raw and '"\\nmodlib="' in menu_raw and 'line.rfind("skin=", 0)' in menu_raw and 'line.rfind("modlib=", 0)' in menu_raw
for _row in ('RD_ROW(SETTINGS_P, "Menu skin", "Menu skin", "")', 'RD_ROW(SETTINGS_P, "Mod library", "Mod library", "")'):
    assert _row in layout, _row
assert "else if (vhmodlib::shown(activePage)) vhmodlib::drawLibrary();" in menu_raw
assert "case HIT_MODLIB:" in menu_raw and "vhmodlib::libraryClick(it->arg, x, y);" in menu_raw

assert "vhmodlib::everyFrame(g_book.way.back());" in menu_raw
_tabs = _lib[_lib.index("void applyTabs() {"):]
_tabs = _tabs[:_tabs.index("\n}\n")]
assert "std::vector<int>{MODS_LIBRARY_P}" in _tabs and "std::vector<int>{MODS_BUILTIN_P, MODS_P}" in _tabs, "new: the library; classic: both older pages"
assert "if (vhmodlib::g_mode == 0 && (page == MODS_BUILTIN_P || page == MODS_P || page == LUA_P)) return MODS_LIBRARY_P;" in redesign
# No way of its own to run a mod, no scan, no file read while drawing, nothing kept of the user's paths.
for _word in ("VirtualQuery", "invoke<", "luaL_", "lua_pcall", "CreateThread", "km/h"):
    assert _word not in _lib and _word not in _idx, f"mod library: {_word}"
assert "g_lua.setOn(" in _lib and "g_lua.select(" in _lib and "g_lua.refresh(" in _lib and "vhguide::playMod(" in _lib
assert "if (f.stamp == m.stamp) return f;" in _lib, "a mod's files are read again only when the mod changed"
_reset = _lib[_lib.index("void resetPendingMod() {"):]
_reset = _reset[:_reset.index("\n}\n")]
assert 'L"store.before-reset.json"' in _reset and "std::filesystem::rename(store, kept, ec);" in _reset, "a reset keeps the old file"
assert "remove_all" not in _lib and "std::filesystem::remove(store" not in _lib
assert "reset.held.question = " in _lib and "reset.held.red = true;" in _lib and "apply.held.question = " in _lib and "del.held.red = true;" in _lib
assert "vhmods::scrubPaths(" in _lib and "vhmods::exportJson(" in _lib

_theme = (ROOT / "menu" / "theme.h").read_text(encoding="utf-8")
assert "enum Skin { STANDARD = 0, SLATE = 1 };" in _theme and "inline uint32_t slateRgb(uint32_t rgb) {" in _theme
assert "if (skin() == SLATE) return (detail::slateRgb(rgba >> 8) << 8) | (rgba & 0xFF);" in _theme, "the skin keeps a colour's alpha"
assert "case 0x4FF0C0: return 0x91D5C7;" in _theme and "case 0x05080C: case 0x06080E: return 0x20292E;" in _theme
print("mod library checks PASS")

# 2026-12-22: widgets with motion, the Pulse look, the speed limit sign, snapping, notifications
_motion = (ROOT / "menu" / "widget_motion.inc").read_text(encoding="utf-8")
_pulse = (ROOT / "menu" / "widget_pulse.inc").read_text(encoding="utf-8")
_extras = (ROOT / "menu" / "speedo_extras.inc").read_text(encoding="utf-8")
_gs = (ROOT / "menu" / "game_state.inc").read_text(encoding="utf-8")
_hud = (ROOT / "menu" / "hud_widgets.inc").read_text(encoding="utf-8")
assert _gs.index('#include "widget_motion.inc"') < _gs.index('#include "widget_pulse.inc"') < _gs.index('#include "speedo_extras.inc"')
for _word in ("VirtualQuery", "CreateThread", "km/h", "Sleep("):
    assert _word not in _motion and _word not in _pulse and _word not in _extras, f"widgets: {_word}"
assert "int g_motion = 2;" in _motion and "bool g_stepBack = false;" in _motion, "stepping back is the player's choice"
_looks = (ROOT / "menu" / "widget_looks.h").read_text(encoding="utf-8")  # one table for the row, the arrange screen, SETTINGS > Designs and the setup
_names = re.findall(r'^    \{"\w+", "([^"]+)", "', _looks, re.M)
assert _names[1:] == ["Game dark", "Game light", "No background", "Glass", "Pulse", "Slate", "Modern"] and _names[0].startswith("VINC"), "the looks so far stay where they are: the files keep their number"
# 2026-12-26: Slate, an additional look at the end of the list; seven displays keep theirs (tests/widgetlooktest.cpp), and the raw arrays are
# written only where a look was asked for with vhwlook
assert 'oneOf("Skin for all widgets", &g_skinAll, vhwlook::lookNames(), [](int i) { vhgs::designAll(i); }' in menu_raw and "D_PULSE, D_SLATE, D_MODERN, kDesigns }" in _gs
assert "setDesign(g_editWidget, part - E_DESIGN0)" in _gs and "vhwlook::drawnAs(widget, designOf(widget))" in _gs
assert "VirtualQuery" not in (ROOT / "menu/widget_slate.inc").read_text(encoding="utf-8")
for _call in ("vinco::draw::polygonBlend(", ".font(VINCO_FONT_NARROW, weight)"):
    assert _call in _pulse, _call


assert "overlaySetToastPlace(place);" in _hud
for _row in ("What is shown when", "Widget motion", "Widgets step back when idle", "Notification place", "Speed limit sign", "Warning lights in the speedometer",
             "Notification style", "Panel text size", "Panel time", "Amount of messages", "Answer key: yes", "Answer key: no", "Use key at a prompt",
             "Phone apps", "Phone apps key", "Phone size", "Phone apps size"):
    assert f'"{_row}"' in _hud and f'RD_ROW(MISC_P, "{_row}", "{_row}", "")' in layout, _row
    for _l in ("de", "es"):
        assert f"\n{_row} => " in (ROOT / "lang" / f"{_l}.txt").read_text(encoding="utf-8"), (_l, _row)
assert "_0x0E2EAF351DD42328" in _gs, "the road's limit comes from the game (three limits proven in the log of 2026-12-22)"
assert '{"Off", "On", "Only the widgets"}' in (ROOT / "menu" / "launch_screen.inc").read_text(encoding="utf-8")
assert "g_magnet" in _gs and "g_guideX" in _gs, "the magnet shows where it caught"
assert '{"Real mirror", "Drawn view", "Simple blocks", "Small cars"}' in _hud, "the real mirror first, the older pictures stay, in their order"
print("widget motion checks PASS")

# Street names (2026-12-22): one line that belongs to the compass, fed slowly, with room for what the game writes.
_names = (ROOT / "menu" / "street_names.h").read_text(encoding="utf-8")
assert 'oneOf("Street names", &g_streetNames, {"Off", "When the street changes", "Always"})' in _hud and 'RD_ROW(MISC_P, "Street names", "Street names", "")' in layout
assert "next = now + 500;" in _hud and "Out<uint32_t> road, crossing;" in _hud, "asked twice a second, aligned and larger than needed"
assert "nativeExists(vhstreet::kNative)" in _hud and "newUnknown(a.unknown)" in _hud, "never called where it is missing; unknown codes are logged once"
assert "0x4B3E1B3FD14BEF8D" in _names and '{"PATHFIND::GET_STREET_NAME_AT_COORD", 0x4B3E1B3FD14BEF8Dull, "vVaa"}' in (ROOT / "menu" / "luanatives.h").read_text(encoding="utf-8")

for _word in ("0x000NULL/vicehook", "DarthPotato/street-names"):
    assert _word in (ROOT / "NOTICE.md").read_text(encoding="utf-8"), "credit: " + _word
print("street names checks PASS")

# Names on the world map (2026-12-22): drawn over the map by a thread of their own that only reads, on from the start (2026-12-29), never on another build.
_mapn = (ROOT / "menu" / "map_names.inc").read_text(encoding="utf-8")
_mapc = (ROOT / "menu" / "map_camera.h").read_text(encoding="utf-8")
_mapp = (ROOT / "menu" / "map_probe.inc").read_text(encoding="utf-8")
assert "int g_on = 1," in _mapn and 'oneOf("Names on the world map", &g_on, {"Off", "On (in testing)"})' in _mapn, "the player missed them: on from the start"
for _row in ("Names on the world map", "World map: what is named", "World map: names pack"):
    assert f'oneOf("{_row}"' in _mapn and f'RD_ROW(MISC_P, "{_row}", "{_row}", "")' in layout, _row
assert 'oneOf("Places on the world map", &g_places, {"Off", "Symbols and names", "With our own list", "Symbols with legend"})' in _mapn and 'RD_ROW(MISC_P, "Places on the world map", "Places on the world map", "")' in layout
assert "if (!vhgs::ready() || !cam.ready()) g_usable = BUILD;" in _mapn and "i.held.locked = true;" in _mapn, "another build: grey, with a reason"

assert "g_covered = static_cast<bool>(::g_open);" in _mapn, "the names make room for the menu"
for _word in ("VirtualQuery", "WriteProcessMemory", "VirtualProtect", "nativeExists", "km/h"):
    assert _word not in _mapn and _word not in _mapc, f"world map: {_word}"

_thread = _mapp[_mapp.index("struct MapLook"):_mapp.index("// ---- the steps")]
assert not re.search(r"\b(?:HUD|ENTITY|PLAYER|CAM|MISC)::|g_luaGame|vhpanels", _thread), "the test's thread calls no native and draws no panel"
_rt = (ROOT / "menu" / "release_test.inc").read_text(encoding="utf-8")
assert '#include "map_probe.inc"' in _rt and "if (all || g_doMap) addMap();" in _rt and "    mapEnd();\n" in _rt and "    mapWorkerStop();\n" in _rt
assert 'vhrt::g_doMap = has("map")' in (ROOT / "menu" / "release_auto.inc").read_text(encoding="utf-8")
assert "&vhmap::g_pack) return false;" in menu_raw, "a list of files is not kept by its number"
assert "vhmap::shutdown();" in menu_raw and "vhmap::tick()" in menu_raw
print("world map names checks PASS")

# 2026-12-22: the game's own menu from ours (menu/game_bridge.inc): held off, handed over, put back, and nothing of the game's is saved by a test.
_gb = (ROOT / "menu" / "game_bridge.inc").read_text(encoding="utf-8")
_bp = (ROOT / "menu" / "bridge_probe.inc").read_text(encoding="utf-8")
assert '#include "game_bridge.inc"' in menu_raw and 'VH_PERF_CALL("gameBridge", vhgame::bridgeTick());' in menu_raw and "    vhgame::shutdown();" in menu_raw
assert '#include "bridge_probe.inc"' in _rt and "if (all || g_doBridge) addBridge();" in _rt and "    bridgeEnd();\n" in _rt
assert 'vhrt::g_doBridge = has("bridge")' in (ROOT / "menu" / "release_auto.inc").read_text(encoding="utf-8")
assert "g_noIdle = false" in _gb and "g_keys.join()" in _gb, "the idle camera and the keys are given back when the menu goes"
assert "g_teller.hold = true" in _bp and _bp.index("g_teller.hold = true") < _bp.index("vhgame::set(key"), "a test's change is never handed to the game"
assert "PAGE_SAVE" not in _bp and "PAGE_LOAD" not in _bp and "0x25B9A814D864F969" not in _gb + _bp, "no test and no bridge saves or loads"
print("game menu bridge checks PASS")

# Notifications and questions (2026-12-22): one system for the menu, the talk menu and the mods.
_core = (ROOT / "menu" / "notes_core.h").read_text(encoding="utf-8")
_queue = (ROOT / "menu" / "notes_queue.inc").read_text(encoding="utf-8")
_notes = (ROOT / "menu" / "notes.inc").read_text(encoding="utf-8")
_talkm = (ROOT / "menu" / "talk_menu.inc").read_text(encoding="utf-8")

# 2026-12-22: apps on the game's phone. The game's own phone is never taken away: no script is ended, its key is not blocked, and
# ours shut when anything about it changes.
_phone = "".join((ROOT / "menu" / f).read_text(encoding="utf-8") for f in ("phone.inc", "phone_state.inc", "phone_core.h"))
for _no in ("TERMINATE", "gamemodes\"", "g_phoneKeys", "DESTROY_MOBILE", "VirtualQuery"):
    assert _no not in _phone, "phone apps: " + _no
assert "0x562E4C2A72A20A2F" in _phone and "0xECDA45FE2912BC38" in _phone, "the handset is asked for in both hands, not only as a weapon"
assert "IS_PLAYER_BEING_ARRESTED(mine, TRUE)" in _phone and "IS_ENTITY_DEAD(mine)" in _phone, "an arrest and a death close the apps"
_look = (ROOT / "menu" / "phone_look.inc").read_text(encoding="utf-8")
assert "phoneBackKeys()" in _look and "'E'" not in _look + (ROOT / "menu" / "phone_probe.inc").read_text(encoding="utf-8"), "the test never presses a fixed key to put the phone away"
assert 'shut("the game\'s phone changed")' in _phone and "transformed()" in _phone and "g_phone.isOpen()" in _phone
assert "blockGameInput(" in _phone and _phone.count("blockGameInput(") == 1, "the game's input is ours only while the apps are open"
assert "g_phone.isOpen() && now - since > 60000 && calm && could()" in _phone, "the game's phone falls asleep: ours stays open (2026-12-26)"
# 2026-12-26: our key takes the phone out of the pocket for ours, and the game's own is never seen. It presses keys, it blocks none.
_take = (ROOT / "menu" / "phone_take.inc").read_text(encoding="utf-8")
assert "blockGame" not in _take and "sendKey(std::exchange(held, 0), true)" in _take, "the phone from the pocket: no key of the game is blocked, none is left held"
assert "if (g_phone.isOpen() || g_fetch.hides())" in _phone and "if (!g_fetch.hides() && !g_stow) handsetBack();" in _phone and "if (s < 0 && g_hidden.valid()) g_stow = now;" in _phone and "veil(coming ? phoneModel(mine) : 0" in _phone and "ENTITY::REMOVE_MODEL_HIDE(" in _take, "the game's handset is out of sight from before its first frame until it has left the hand (2026-12-28)"
assert "int g_cards = 0" in _queue, "the panels are the standard, the cards a choice"
assert "showNotification(" in _queue, "the old cards stay as a choice"
assert "kGuard = 0.25f" in _core, "the first quarter of a second takes no key"
assert 'finish("", "closed")' in _core and '"timeout"' in _core, "leaving is never a yes"
assert "vhpanels::ask(" in _talkm and "draw::fill(" not in _talkm.split("bool talkHint(")[0], "the talk menu uses the panels"
# One look for every hint that offers a key (the user, 2026-12-26): only drawPrompt() in notes_core.h draws one. Mods ask for it with vh.prompt.
assert _core.count("static void pill(") == 1 and "Notes::pill(c, look, b)" in _phone, "the line beside the phone has the look of every hint"
assert "wText(" not in _talkm and _core.count("void drawPrompt(") == 1, "the right click on somebody has no hint of its own look"
for _lua in sorted((ROOT / "mods-builtin" / "scripts").rglob("*.lua")):
    if _lua.name.endswith("test.lua"): continue
    _said = _lua.read_text(encoding="utf-8")
    assert "vh.hud.hint(" not in _said, f"{_lua}: the game's big hint box is a second look, use vh.prompt or vh.note"
    assert not re.search(r"draw_text\([^\n]*\"(Press|Hold|Tap) ", _said), f"{_lua}: a key is offered with vh.prompt, not with a text of its own"



# 2026-12-26: the small look of talks and notices (menu/notes_small.h) beside the one before, which stays as it was (tests/support/notes_before.h).
assert "int g_look = 0" in _queue and "if (s.small) return drawSmall(c, s);" in _core and "if (!g_look) wear(s);" in _notes, "the small look is the standard, the one before a choice"
_small = (ROOT / "menu" / "notes_small.h").read_text(encoding="utf-8")
assert "drawPrompt" not in _small and "pill(" not in _small, "no second look for the hint that offers a key"
assert "s.talk = talk && !asks" in _notes and "now - since < 3000" in _notes, "the right click's hint steps aside for the game's own, three seconds at most"
assert "if (!vhpanels::g_look) return drawSmallCard();" in (ROOT / "menu" / "guide_card.inc").read_text(encoding="utf-8"), "the guide card is of the same family"
_solid = (ROOT / "menu" / "hud_widgets.inc").read_text(encoding="utf-8")
assert 'oneOf("How solid small windows are", &vhscreens::g_solid' in _solid and "vhscreens::g_solid" in _notes, "one row says how solid shops and notices are"
print("notification and question checks PASS")
# 2026-12-22: clean pages. The pictures themselves are measured by tests/page_fit_test.py; here is what it cannot see.
_vst = (ROOT / "menu" / "vehicle_studio.inc").read_text(encoding="utf-8")
assert _vst.count("putDown(myVehicle())") >= 3, "the workshop puts a hanging car on the ground: on the way in, on the way out and when the menu closes over it"
_rt = (ROOT / "menu" / "release_test.inc").read_text(encoding="utf-8")
assert "putDown(" in _rt and "vehicle-after-the-studio" in _rt, "the release test measures the car after the workshop"
for _f in ("talk_menu.inc", "other_people.inc", "character_studio.inc", "redesign_view.inc"):
    assert "shownPersonName(" in (ROOT / "menu" / _f).read_text(encoding="utf-8"), ("no hash as a person's name", _f)
# Files are written by a thread (menu/late_writer.cpp): a text that is still on its way must not bring back what you have taken away,
# and the copy of your widgets goes only when your own file is on the disk again.
def _order(name, *parts):
    text, at = _all[ROOT / "menu" / name], 0
    for part in parts:
        at = text.find(part, at)
        assert at >= 0, f"{name}: {part} is missing, or not in its place"
_order("menu.cpp", "bool writeUnlockFile(bool on)", "filecore::forget(path), std::filesystem::remove(path, ec)")
_order("menu.cpp", "void forgetSettings()", "filecore::settle(path)", "std::filesystem::rename(path, old, ec)", "filecore::forget(path)")
_order("mod_library.inc", "filecore::settle(store)", "std::filesystem::rename(store, kept, ec)", "filecore::forget(store)")
_order("game_state.inc", "void savePlaces()", "g_placesText = vhplaces::fileText(placesNow()), g_testCopy.look();", 'g_widgetFile.write(menuFile(L"VINCO_Widgets.ini"), g_placesText)')
_order("game_state.inc", "void keepForTest()", "savePlaces()", '!g_widgetFile.unread() && !g_testCopy.make(menuFile(L"VINCO_Widgets.before-test.ini"), g_placesText)')
_order("game_state.inc", "void backFromTest()", "savePlaces()", "if (g_widgetFile.unread()) return;", 'filecore::settle(menuFile(L"VINCO_Widgets.ini"))', "g_testCopy.mayGo(), tickTestCopy();")
_order("menu.cpp", "vhrt::tick()", "vhgs::tickTestCopy();")
assert "before-test" not in "".join(l for l in _all[ROOT / "menu" / "game_state.inc"].splitlines() if "remove(" in l), "only CopyBeside (kept_file.h) takes the copy of your widgets away: it looks at the file first"
print("clean page checks PASS")

# Code review, round 2 (2026-12-25): what was found in the menu core and can be read from the source.
_r2 = menu_raw
_pp = (ROOT / "menu" / "platform_pages.inc").read_text(encoding="utf-8")
# the prop editor takes a prop by the thing itself, never by its place in a list that moves
for _fn in ("Entity pickedProp() {", "void propDelete(bool all) {", "void propSaveSet(std::string name) {"):
    _b = _pp[_pp.index(_fn):]
    _b = _b[:_b.index("\n}\n")]
    assert "g_spawned[" not in _b and "propAt(" in _b, _fn + " reads the prop itself"
assert "g_spawned.size() >= kSpawnedMost" in _r2 and "g_spawned.size() >= 64" not in _r2, "the list of what you spawned drops what is gone first"
# a part that was taken off again before it had shown is not written down as refused
_fit = _r2[_r2.index("void wsFitVehiclePart(uint32_t item, const std::string& name) {"):]
_fit = _fit[:_fit.index("\n}\n")]
assert _fit.index("wsForgetPending(v, static_cast<uint32_t>(slot))") < _fit.index("wsPut(v, item);"), "another part for the same place: the first is no longer judged"
_off = _r2[_r2.index("void wsRemoveVehicleParts() {"):]
assert "wsForgetPending(v, 0);" in _off[:_off.index("\n}\n")], "parts taken off: none of them is judged"
assert 'filecore::writeSoon(menuFile(L"VINCO_PartsRefused.tsv")' in _r2, "the refused parts are not written on the script thread"
# the pictures' pages are kept on every page that draws them
assert "activePage == WEAPON_LIBRARY_P || activePage == CLOTHING_LIBRARY_P || activePage == CANDIDATES_P);\n    if (pictures || activePage == VEH_GARAGE_P) g_thumbPages.BeginFrame();" in _r2
# the 33rd person you shoot at gets the factor too
_aim = _r2[_r2.index("void moreTickAimedDamage(Ped p) {"):]
_aim = _aim[:_aim.index("\n}\n")]
assert "if (g_moreAimedPeds.size() >= kMaxAimedPeds) return;" not in _aim and "IS_ENTITY_DEAD(a.ped" in _aim
# what became yours is let go by Freeze world AI
_fz = _r2[_r2.index("void tickFreezeAi(const Ped& self, ULONGLONG now) {"):]
_fz = _fz[:_fz.index("\n}\n")]
assert _fz.index("ENTITY::FREEZE_ENTITY_POSITION(v, FALSE);") < _fz.index("for (const Ped& p : peopleNearby(radius, 32))"), "your car is let go before the next round freezes"
# a library spawn is let go only after VINCOHook has ended its ticket itself (audit, part 1)
_hook_limit = int(re.search(r"constexpr uint64_t kGiveUpAfter = (\d+);", (ROOT / "hook" / "tasks.h").read_text(encoding="utf-8"))[1])
_own_limit = int(re.search(r"constexpr ULONGLONG kLibraryTicketWaits = (\d+);", _r2)[1])
assert _own_limit >= _hook_limit + 5000 and "if (state == 1 && waited <= kLibraryTicketWaits) { ++i; continue; }" in _r2, "a ticket the hook still works on is kept"
# no walk through a folder that throws when a step fails
assert not re.search(r"for \((?:const )?auto&? \w+ : std::filesystem::directory_iterator", _r2), "menu.cpp: directory walks go step by step with an error code"
print("code review round 2 checks PASS")

# 2026-12-31: the displays in the look VINCO stand on dark glass in every colour mode; what is low and the lights of the police obey "Widget motion"
_gs = (_root / "menu" / "game_state.inc").read_text(encoding="utf-8")
for _fn in ("void wText(const char* s, float x, float y, float size, uint32_t c, int align) {", "void wRect(float x, float y, float w, float h, uint32_t c) {"):
    _body = _gs[_gs.index(_fn):]
    _body = _body[:_body.index("\n}\n")]
    assert "if (!styled()) return vinco::draw::" in _body and "vhtheme::onDark(" in _body, "words and bars of the displays fit their dark glass"
_edit = _gs[_gs.index("void drawEditPanel(int hot) {"):]
assert "vhtheme::text(" not in _edit[:_edit.index("\n}\n")], "the panel of a display is dark in every mode"
for _file, _calls in (("status_widget.inc", 3), ("mod_meters.inc", 1), ("wanted_widget.inc", 1), ("weapon_widget.inc", 2), ("modern_widgets.inc", 2)):
    _w = (_root / "menu" / _file).read_text(encoding="utf-8")
    assert _w.count("breathing(") == _calls, _file
    assert not [l for l in _w.split("\n") if "std::sin(" in l and "GetTickCount64()" in l and "g_motion" not in l], f"{_file}: a pulse that does not ask for the motion"
assert "st.noticed && blinking(380)" in (_root / "menu" / "wanted_widget.inc").read_text(encoding="utf-8")
print("display checks PASS")

# 2026-12-26: the two looks of our pause page. Whose page opens is a setting whose first choice stays the game's own.
_esc = (_root / "menu" / "esc_menu.inc").read_text(encoding="utf-8")
_look = (_root / "menu" / "esc_look.h").read_text(encoding="utf-8")
assert 'int g_style = 0;' in _esc and 'number(ini, "pausepage", 0, 0, 1)' in _esc, "the game's own pause menu is the first choice"
assert 'oneOf("Look of the pause page", &g_look, {"See-through", "As before"}' in _esc and 'number(ini, "pauselook", ec::OPEN_LOOK' in _esc
assert "vhtheme::" not in _esc.split("struct Runner {")[1].split("void addRows()")[0], "the page's own thread does not ask theme.h for colours"
assert not re.search(r"\b(?:HUD|CAM|MISC|PED|ENTITY|CLOCK)::", _look), "the look asks the game nothing"
assert "putBack(kEscLookRow), putBack(kEscSolidRow)" in (_root / "menu" / "esc_probe.inc").read_text(encoding="utf-8"), "the release test gives the rows their values back"
print("pause page checks PASS")
