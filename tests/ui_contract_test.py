#!/usr/bin/env python3
"""Static source contract checks for ViceMenu page/hit-region wiring."""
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
overlay = (ROOT / "src/overlay.cpp").read_text(encoding="utf-8")
input_cpp = (ROOT / "src/input.cpp").read_text(encoding="utf-8")
cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
weapon = (ROOT / "menu/weapon_catalog.h").read_text(encoding="utf-8")

# Page count must match the allocated page vector and navigation references.
page_enum = re.search(r"enum \{(.*?)\};", menu, re.S)
assert page_enum, "page enum missing"
pages = [x.strip() for x in page_enum.group(1).replace("\n", " ").split(",") if x.strip()]
assert len(pages) == 76, f"expected 76 pages, got {len(pages)}"
assert "constexpr size_t kPageCount = 76;" in menu and "g_pages.resize(kPageCount)" in menu
_upstream_raw = (ROOT / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
_upstream_inc = unwrap_perf(_upstream_raw)
_upstream_inc += (ROOT / "menu" / "kerosene_ports.inc").read_text(encoding="utf-8")
_upstream_inc += (ROOT / "menu" / "tester_tools.inc").read_text(encoding="utf-8")
for page in pages:
    assert f"g_pages[{page}]" in menu or f"g_pages[{page}]" in _upstream_inc or f"replacePageItems({page}," in _upstream_inc \
        or f"RD_TAB({page}," in layout or f"rdTabBegin({page}," in redesign, f"page {page} has no page definition"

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
assert len(grouped) == len(set(grouped)) == 35, f"35 tabs, each once: {grouped}"
# Every other page is a sub-page of one tab or a storage page whose rows the tabs show (menu redesign 2026-12-19).
def _cases(fn):
    body = redesign[redesign.index(fn):]
    body = body[:body.index("\n}\n")]
    return body
_parents, _storage = _cases("int rdParentTab(int page)"), _cases("int rdStorageTab(int page)")
for page in pages:
    if page in grouped:
        continue
    assert (f"case {page}:" in _parents) != (f"case {page}:" in _storage), f"page {page} is neither a sub-page nor storage"
for target in re.findall(r"return ([A-Z_]+_P);", _parents + _storage):
    assert target in grouped, f"{target} is not a tab"
assert "drawHubChrome(activePage)" in menu and '#include "hub_ui.h"' in menu and '#include "vice_ui.h"' in menu
for key in ("VK_NUMPAD7: return K_TAB_PREV", "VK_NUMPAD9: return K_TAB_NEXT",
            "take(K_PREV)) cycleMenuGroup(-1)", "take(K_TAB_NEXT)) cycleMenuPage(1)", "g_groups.remember(rdNavTab(page))"):
    assert key in menu, f"hub input wiring missing: {key}"
assert "vhui::homeMove(g_homeFocus" in menu and "kHomeTileCount = vhui::kHomeCount" in menu
assert "add_test(NAME hubtest COMMAND hubtest)" in cmake
# Topic sorting: money and wanted level belong to PLAYER, the vehicle pages to GARAGE, SYSTEM only
# holds display, settings and tools; at most five page tabs per group.
group_rows = re.findall(r"\{([A-Z_, ]+)\}", groups.group(1))
assert "ME_VITALS_P, ME_MOVES_P, ME_WANTED_P, ME_LOOK_P, ME_VIEW_P" in group_rows
assert "INV_WEAPONS_P, INV_WORKSHOP_P, INV_ITEMS_P" in group_rows
assert "VEH_THIS_P, VEH_HANDLING_P, VEH_GARAGE_P, VEHICLE_HANGAR_P, VEH_WORKSHOP_P" in group_rows
assert "GO_TO_P, PLACES_P" in group_rows and "TIME_WEATHER_P, CITY_P, BUILD_P, STORY_TAB_P" in group_rows
assert "SET_MENU_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P" in group_rows and "RES_DISCOVERY_P, RES_LIBRARIES_P, RES_EXPLORER_P, RES_SIGNALS_P, RES_GAPS_P" in group_rows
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
assert "if (item.lab) { item.disabled = !on;" in labs_page and "i.disabled = !g_labsEnabled;" in menu
assert "{SET_MENU_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P}" in menu and 'case LABS_P: return "Labs";' in menu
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
assert "&g_reserveAmmo, [](bool on) {" in menu and "_0xB97496400434A90C(me(), FALSE)" in menu
assert "g_reserveAmmo" not in labs_page and "g_labs.ammoReserve" not in menu

# Signal recorder: master OFF at start, tracer source opt-in, no thread/file before Recording ON,
# the file is written by the recorder's worker only, the tracer reaches plugins through C exports.
core_h = (ROOT / "src/core.h").read_text(encoding="utf-8")
trace_cpp = (ROOT / "src/trace.cpp").read_text(encoding="utf-8")
recorder_h = (ROOT / "menu/signal_recorder.h").read_text(encoding="utf-8")
assert '#include "signal_recorder.h"' in menu and "{SET_MENU_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P}" in menu
assert "bool g_signalsEnabled = false;" in menu and "bool g_sigNatives = false," in menu
assert menu.count("->SetEnabled(") == 1 + menu.count("g_catalogLogger->SetEnabled("), "recorder enabled only by its switch"
assert "g_signals->SetEnabled(on);" in menu[menu.index("void setSignalsEnabled(bool on)"):menu.index("void buildSignalsPage()")]
shutdown = menu[menu.index("void shutdownMenuPlugin() {"):]
assert "g_signals->Stop();" in shutdown and "delete g_signals;" in shutdown
assert "sigStopOurTrace(\"recording OFF\")" in menu and "sigStopOurTrace(\"source off\")" in menu
for fn in ("vhTraceNatives", "vhTraceCount", "vhTraceStop", "vhTraceStatus", "vhTraceActive", "vhTraceNext"):
    assert f"VH_CORE_API" in core_h[core_h.index(fn) - 60:core_h.index(fn)], f"{fn} must be exported"
    assert fn + "(" in trace_cpp, f"{fn} not defined in trace.cpp"
assert "std::ofstream" in recorder_h and "std::ofstream" not in menu[menu.index("// Signal recorder (System > Signals)"):menu.index("void tickHeld() {")]
assert "kRecorder" in recorder_h and "rotateBytes = 2u << 20" in recorder_h and "historyBytes = 4u << 20" in recorder_h
assert "add_test(NAME signaltest COMMAND signaltest)" in cmake

# Model naming: user names go through the logger (own file), typing is layout-aware, traits use entity
# natives only. Model-hash natives with an unverified argument width are never called.
assert "SetUserName(" in menu and "ToUnicodeEx(" in menu and "g_nameTextLock" in menu
assert "PED::IS_PED_MALE(e)" in menu and "VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(e)" in menu
for native in ("IS_THIS_MODEL_A_BOAT(", "IS_THIS_MODEL_A_TRAIN(", "GET_VEHICLE_MODEL_NUMBER_OF_SEATS(", "GET_MODEL_DIMENSIONS("):
    assert "::" + native not in menu, f"{native} must not be called before its argument width is verified"
logger_cpp = (ROOT / "menu/catalog_logger.cpp").read_text(encoding="utf-8")
assert "ViceHook_UserNames.tsv" in logger_cpp and "ViceHook_ModelTraits.tsv" in logger_cpp
assert logger_cpp.count('"ViceHook_ModelNames.tsv"') == 1, "the dictionary is only ever read"
assert "std::ofstream" not in logger_cpp[logger_cpp.index("bool CatalogLogger::ParseNameFile"):logger_cpp.index("void CatalogLogger::LoadUserData")]

# Thumbnail atlas: only an index and a page cache; previews come from files, never generated in the menu.
thumbs = (ROOT / "menu/thumb_atlas.h").read_text(encoding="utf-8")
assert "class AtlasIndex" in thumbs and "class PageCache" in thumbs and "kTilesPerPage = kCols * kRows" in thumbs
assert '#include "thumb_atlas.h"' in menu and "drawImageRegion(texture" in menu and "NO PREVIEW" in menu
assert "g_thumbPages.BeginFrame()" in menu and menu.count("g_thumbPages.ReleaseAll()") >= 3
for writer in ("CreateEncoder", "savePng", "WriteSource", "ofstream"):
    assert writer not in thumbs, f"atlas code must not write images ({writer})"
assert "add_test(NAME thumbtest COMMAND thumbtest)" in cmake

# Mouse lifecycle and game-input suppression must be connected at the source level.
for symbol in ("overlaySetMouseMode", "overlayMousePosition", "overlayTakeMouseWheel"):
    assert symbol in menu and symbol in overlay, f"missing overlay mouse API {symbol}"
assert "WM_MOUSEACTIVATE" in overlay and "MA_NOACTIVATE" in overlay
assert "WS_EX_TRANSPARENT" in overlay
for symbol in ("hkGetCursorPos", "hkSetCursorPos", "hkClipCursor", "hkShowCursor",
               "hkGetRawInputData", "hkGetRawInputBuffer", "suppressRawMouse"):
    assert symbol in input_cpp, f"missing input suppression hook {symbol}"
assert "GetRawInputData" in input_cpp and "GetRawInputBuffer" in input_cpp
assert "VH_BLOCK_MOUSE" in input_cpp and "VH_BLOCK_MOUSE" in menu

# Keyboard and mouse only: F4 toggles the menu, no pad button is a menu key, and the game's
# mouse look stays frozen while it is open and is put back without a jump when it closes.
key_map = menu[menu.index("Key keyOfPrimary(DWORD vk)"):menu.index("// \"Identify model\" dialog")]
assert "case VK_F4: return K_OPEN;" in key_map and "VK_F3" not in menu, "F4 (only) opens the menu"
assert 'TC("F4", f4 - 27, cy - 13, 26, 12.5f, kMint, 1);' in (ROOT / "menu/vice_ui.h").read_text(encoding="utf-8"), "footer shows F4"
# 0.8.3 (roadmap P1, better controller use): the pad is a menu key only through padKeyOf, only while the opt-in switch
# "Game pad drives the menu" is ON (OFF by default); keyOfPrimary stays keyboard only.
assert "VK_GAMEPAD" not in key_map and "padButtonsRaw" not in menu, "keyOfPrimary must not map pad buttons"
_pad = menu[menu.index("// Game pad (0.8.3, opt-in)"):menu.index("std::string vkName(int vk);  // upstream_features.inc")]
assert menu.count("VK_GAMEPAD") == _pad.count("VK_GAMEPAD"), "pad buttons are read in padKeyOf only"
assert "bool g_padMenu = false;" in menu and "if (k == K_NONE && g_padMenu) k = padKeyOf(vk, isUpNow != FALSE);" in menu
assert "case VK_ESCAPE: return K_BACK;" in key_map
main_loop = menu[menu.index("        handleInput();\n        tickHeld();"):]
main_loop = main_loop[:main_loop.index("WAIT(0);")]
mini = (ROOT / "menu" / "mini_bar.inc").read_text(encoding="utf-8")
assert "blockInputForMenu();" in main_loop
assert "if (!miniPlayThrough() || g_miniSwitchHold) return blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE);" in mini
assert "g_holdBlockAfterClose" in main_loop and "closingInputHeld()" in main_loop, \
    "keys/buttons held while closing must not reach the game"
set_cursor = input_cpp[input_cpp.index("BOOL WINAPI hkSetCursorPos"):input_cpp.index("BOOL WINAPI hkClipCursor")]
assert "g_frozenCursor = POINT{x, y}" in set_cursor, "game re-centre point must become the frozen cursor"
get_cursor = input_cpp[input_cpp.index("BOOL WINAPI hkGetCursorPos"):input_cpp.index("BOOL WINAPI hkSetCursorPos")]
assert "g_setCursorPos(g_frozenCursor.x, g_frozenCursor.y)" in get_cursor, "cursor restored when the block ends"
generic = menu[menu.index("void genericListInput(int activePage) {"):menu.index("bool gameWindowFocused()")]
assert "overlayTakeMouseWheel()" in generic, "generic pages scroll with the wheel"
# Scroll bars are clickable and draggable (click jumps, held button follows the mouse, release ends the drag).
assert "vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_PAGE);" in menu
assert "vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_SEARCH);" in menu
assert "else if (mouseDown && g_scrollDrag.list != SCROLL_NONE)" in menu and "if (!mouseDown) g_scrollDrag = {};" in menu
assert "g_scrollDrag = {};" + chr(10) + "    overlaySetMouseMode(open && !(g_panelStyle == 1 && g_miniPlay));" in menu, "drag ends when the menu opens or closes"
assert "std::round" in overlay, "rectangle edges must snap to physical pixels"
paint_fn = overlay[overlay.index("void paint("):overlay.index("DWORD WINAPI overlayThread")]
assert "CreateTextFormat" not in paint_fn and "g_textFormats.get(dw, px, it.align)" in paint_fn, "text formats are cached"
assert "kFastRepaintMs = 16, kSlowRepaintMs = 33" in overlay and "pending = true;" in overlay, "full-window repaints are capped (adaptive 60/30 per s)"
assert "g_minRepaintMs = st.recent > 10.0 ? kSlowRepaintMs : kFastRepaintMs;" in overlay, "slow repaints fall back to ~30/s"
assert "overlay: %u repaints in" in overlay, "repaint statistics are logged"
# Settings page: save / persistent unlock / reset (round vidata)
assert "void tickRestoreSettings()" in menu and "tickRestoreSettings();" in main_loop, "saved settings restored from the main loop"
assert "L\"ViceMenu_Unlock.ini\"" in menu and "loadUnlockAtStart();" in menu
assert "item.flag == &g_unlockPersist || item.flag == &g_labsEnabled" in menu, "unlock and Labs master are not saved rows"
assert "!item.risk.empty() || (item.disabled && !item.lab)" in menu, "risky rows are never saved or restored"
assert '"Reset every switch and choice to its start value?", true' in menu, "reset asks first"
# Indirect lists: cell 0 is not a verified count, so a clamp there is not counted as an error.
assert "g_decode.countClamped = false;" in menu and "head=0x%llX" in menu
assert "0x080D16FF" in menu, "main menu backing must be opaque"
hub_h = (ROOT / "menu/hub_ui.h").read_text(encoding="utf-8")
# Nearby natives: an address in cell 0 is copied (VirtualQuery + ReadProcessMemory), never dereferenced.
scan = menu[menu.index("std::size_t copyGameMemory("):menu.index("void resetScanFields(")]
assert "VirtualQuery(" in scan and "ReadProcessMemory(GetCurrentProcess()" in scan
assert "PAGE_GUARD | PAGE_NOACCESS" in scan and "MEM_COMMIT" in scan
assert "sizeof(g_indirectCells)" in scan and "ENTITY::DOES_ENTITY_EXIST(e)" in scan
assert "vhdiscovery::isIndirectResult(stats)" in menu and "vhdiscovery::isIndirectResult(o.stats)" in menu
assert "constexpr std::size_t kIndirectMaxBytes = 0x228;" in (ROOT / "menu/nearby_entity_buffer.h").read_text(encoding="utf-8")

# Wallet cash: the cheat table's inventory method, only after build, code-byte and ped-pool checks,
# calls under SEH; SET_PED_MONEY stays as a separate, honestly labelled row.
cash = menu[menu.index("g_pages[CASH_P] = {"):menu.index("g_pages[SETTINGS_P] = {")]
assert "const int kCashAmounts[] = {1000, 2500, 5000, 10000, 20000};" in menu
# The wallet is one $20,000 box: read the balance first, never add past the limit.
assert "constexpr int64_t kWalletCap = 20000;" in menu
wcap = menu[menu.index("constexpr int64_t kWalletCap = 20000;"):menu.index("sehInvAddCash(reinterpret_cast<InvAddItemsFn>")]
assert wcap.index("before < 0) return") < wcap.index("before >= kWalletCap) return") < wcap.index("kWalletCap - before)")
assert "walletAddCash(kCashAmounts[" in cash and "PED::SET_PED_MONEY(player, requested);" in cash
# SET_PED_MONEY's field holds 16 bits (in game $100,000 read back as $34,464): the row clamps to it.
assert "constexpr int kPedMoneyFieldMax = 0xFFFF;" in menu and "kPedMoneyFieldMax)" in cash
assert "max $65,535" in cash
wallet = menu[menu.index("std::string walletAddCash(int64_t requested) {"):menu.index("struct IndirectOutcome {")]
# The shared player-inventory resolve does build, code-byte and ped-pool checks before INV_GET.
inv = menu[menu.index("std::string localInventory(const char* who"):menu.index("int64_t readWalletBalance(")]
checks = [inv.index(x) for x in ("!vhcompat::known()", "kInvGetBytes", "pedSlot(ped, pool)",
                                 "slotAlive(", "reinterpret_cast<InvGetFn>", "plausiblePointer(inventory)")]
assert checks == sorted(checks), "every check must come before the inventory lookup"
checks = [wallet.index(x) for x in ('localInventory("Wallet"', "kInvAddItemsBytes", "plausiblePointer(inner)", "sehInvAddCash(")]
assert checks == sorted(checks), "every check must come before the inventory call"
assert wallet.count("sehInvAddCash(") == 1
w_h = (ROOT / "menu/wallet_inventory.h").read_text(encoding="utf-8")
assert "kCurrencyCash = 0x7C407083u" in w_h and "kMaxAmount = 10000000" in w_h
assert "add_test(NAME wallettest COMMAND wallettest)" in cmake
assert "constexpr uint32_t kDim = 0x06080EFF;" in hub_h and "R(0, 0, kRefW, kRefH, kDim);" in hub_h,     "hub backdrop must be full-screen and opaque (flicker fix: no game image through the overlay)"

# Discovery must gate OFF before the nearby natives and cap each buffer.
scanner = menu[menu.index("void scanDiscovery(bool force)") : menu.index("// Layout probe:")]
gate = scanner.index("!g_catalogLogger->IsEnabled()")
assert gate < scanner.index("scanNearby(true, ctx)")
assert gate < scanner.index("scanNearby(false, ctx)")
assert "kNearbyCapacity = 48" in menu
assert "GET_ENTITY_PLAYER_IS_FREE_AIMING_AT" in scanner
assert "IS_ENTITY_AN_OBJECT" in menu
# The player is never observed as an NPC, and players are blocked as candidate models.
assert 'observeOnce("ped", player)' not in menu
assert "MarkPlayerModel(g_lastPlayerModel)" in scanner
# Nearby buffer sits between guard pages; native faults are visible to the menu.
assert "PAGE_NOACCESS" in menu and "nativeLastFault()" in menu
assert "VH_CORE_API int nativeLastFault();" in (ROOT / "src/core.h").read_text(encoding="utf-8")
# Scans never write libraries directly: new models go to candidates, imports are user actions.
assert "g_catalogLogger->Observe(" not in menu
assert "ObserveExisting(" in menu and "ImportRecord(" in menu
# No file I/O on the game fiber for discovery diagnostics: they go through the worker queue.
assert "QueueDiagnostic(" in menu and "vhLog(\"Discovery scan" not in menu

# Weapon library contains a non-empty dataset and the single-grant limitation is explicit.
weapon_rows = re.findall(r'\{"weapon_[^"]+",\s*"[^"]+",\s*0x[0-9A-Fa-f]+\}', weapon)
assert len(weapon_rows) == 81, f"expected 81 weapon entries, got {len(weapon_rows)}"
assert "EQUIP IF OWNED" in menu
# Single grant ([Lab], gta6master's inventory request): gated by Labs, code bytes checked, ownership polled.
gw = menu[menu.index("void giveWeapon(Hash weapon, const char* name) {"):menu.index("void tickWeaponGive() {")]
assert "if (!g_labsEnabled)" in gw and "kWeaponSubmitBytes" in gw and "txn == txnNone" in gw
assert "localInventory(" in gw and "sehWeaponSubmit(" in gw and "g_weaponGive.until = GetTickCount64() + 5000;" in gw
assert "give.clickable = g_labsEnabled;" in menu and "HIT_WEAPON_GIVE, 0, true};" in menu
assert "if (b.clickable) hit(onHit, r, b.kind, b.arg);" in (ROOT / "menu/vice_ui.h").read_text(encoding="utf-8")
assert "tickWeaponGive();" in menu
wallet_h = (ROOT / "menu/wallet_inventory.h").read_text(encoding="utf-8")
assert "kRvaWeaponSubmit = 0x02EE4C60" in wallet_h and "kRvaInvBalance = 0x00B1EF00" in wallet_h
assert "sizeof(WeaponRequest) == 0x90" in wallet_h
# Click on a generic option row only selects it; only the control itself acts.
assert "wholeRowActs ? controlKind : rowKind, arg);" in menu
assert "HIT_OPTION_SELECT, HIT_OPTION, i);" in menu and "HIT_SEARCH_ROW, HIT_SEARCH_OPTION, index," in menu
assert "listRowControlWidth(kind)" in menu and "inline float listRowControlWidth(int rightKind)" in (ROOT / "menu/hub_ui.h").read_text(encoding="utf-8")
# Explorer: game tables are copied (readGame), never dereferenced; weather list bounded.
ex = menu[menu.index("std::string readGameWeatherList() {"):menu.index("void applyGameWeather() {")]
assert "count > 512" in ex and "row(table + i * kWeatherStride, record, sizeof(record))" in ex and "plausiblePointer(table)" in ex
assert "kLoadoutDescriptions" in menu

# CTest includes both portable logger and nearby-buffer coverage.
assert "add_test(NAME catalogtest COMMAND catalogtest)" in cmake
assert "add_test(NAME nearbybuffertest COMMAND nearbybuffertest)" in cmake
assert "add_test(NAME weaponcatalogtest COMMAND weaponcatalogtest)" in cmake
assert "add_test(NAME discoverytest COMMAND discoverytest)" in cmake

print("ui_contract_test PASS: pages, routing, hit regions, Win32/Raw Input mouse suppression, pixel-aligned opaque panel, scanner gates, player separation, guarded buffer, candidate-only scans and weapon library, hub groups, model naming, thumbnail index")

# Story status (cheat table + gta6master): reading is passive and only on Refresh; setting is [Lab],
# one-time, read back; the criminal setter restores the old score when the tier is not reached.
story = menu[menu.index("const char* kRelationshipTiers[]"):menu.index("void applyGameWeather() {")]
assert "constexpr int kCriminalGameTier[] = {2, 4, 5, 7};" in story and "kTemperamentNotFound = 6" in story
# Round 9: the setters are confirmed in game, so they are normal rows behind the confirm dialog (no Labs gate).
assert 'Story: turn on System > Labs first' not in story
assert "if (!ok) PLAYER::_0x4FA3A918D3A62600(hash, oldScore);" in story
for row in ('confirmed(described(action("Set relationship once"', 'confirmed(described(action("Set Jason criminal status once"',
            'confirmed(described(action("Set Lucia criminal status once"'):
    assert row in story, row
# Round 20: the setters are confirmed in game (2026-12-08), so a Hold row may exist - only as a risky Lab row that
# keeps the old score and condition and writes them back when it goes OFF.
assert 'risky(described(toggle("Hold both criminal statuses at the targets", &g_crimHold' in story, "round 23: out of Labs"
tick_story = story[story.index("void tickStory() {"):story.index("void buildStoryPage() {")]
assert "g_story.pendingRel < 0" in tick_story, "tickStory does nothing unless a set is pending"
print("story checks PASS")

# Snow was removed 2026-12-20 (the game draws hail, not snow): no snow rows, no write into the game's data left.
assert "applySnowPreset" not in menu and "kRvaSnowOverride" not in menu and "trySnowCandidate" not in menu
assert menu.count("WriteProcessMemory(") == 1 and "writeGameFloat(" not in menu  # the garage experiment car record only
print("snow removal checks PASS")

# Cheat table re-check: CE assembler numbers are hex (mov ecx,131 = 305 columns, 305 x 305 = 0x16B59 cells).
assert "kFowCells = 0x16B59, kFowColumns = 0x131," in menu
# Extra [Lab] rows from the table: re-applied only while Labs is ON, all undone on Labs OFF.
assert "moreRestoreAll();" in labs_page and "moreTick(p);" in menu
more = menu[menu.index("void moreRestoreAll() {"):menu.index("void moreTick(Ped p) {")]
for undo in ("_0xBD98CF676638B3A1(FALSE)", "_0xD41C3E867A5D4652(FALSE)", "SET_PED_CONFIG_FLAG(p, 61, TRUE)",
             "moreResetWeapon()", "moreRestoreVehicle(kMoreTopSpeed | kMoreContact)"):
    assert undo in more, f"Labs OFF must undo {undo}"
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
assert "g_labsEnabled && g_more.topSpeed > 0" in veh and "g_labsEnabled && g_more.noContactBoom" in veh
assert len(re.findall(r"\{\"[^\"]+\", -?\d+\.\d+f, -?\d+\.\d+f, -?\d+\.\d+f\}", menu)) == 25, "25 teleport presets"
print("ct extras checks PASS")

# Round 5: read-only balance getters with full prologue + local-ped check; waypoint fallback copies only.
bal = menu[menu.index("constexpr BalanceGetter kBalanceGetters[]"):menu.index("std::string walletBalanceText() {")]
assert "rva + 11 + static_cast<int64_t>(disp) == vhwallet::kRvaLocalPed" in bal
order = [bal.index(x) for x in ("localInventory(\"Balances\"", "balanceGetterOk(base, g.rva)", "sehBalance(reinterpret_cast")]
assert order == sorted(order), "balances: checks before the call"
wp = menu[menu.index("bool readWaypointPlace(Vector3* out) {"):menu.index("void tickWaypointTeleport() {")]
assert "copyGameMemory(" in wp and "!vhcompat::known()" in wp
assert 'confirmed(described(action("Register as personal vehicle"' in menu and 'described(unavailable("Radio: choose station / off")' in menu
print("round5 checks PASS")

# Round 6 / 31: bank deposit ([Lab], two presses, every check and the save copy before the game's own transaction; the
# account's number is never written directly), read-only pool inspector, spawn tracking (delete only what this menu spawned).
bank = menu[menu.index("void bankDeposit(int64_t amount) {"):menu.index("void tickBankBooking() {\n")]
order = [bank.index(x) for x in ("g_bankConfirm.until", "g_bankFaulted) return", "g_bankBooking.until) return", "bodyWho() < 0) return",
                                 "localInventory(\"Bank\"", "gameCodeMatches(base + sg.rva", "balanceGetterOk(base, kRvaBankGetter)",
                                 "kBankCap - before)", "backUpSaves(&folder, L\"bank\")", "sehPay(base, inventory, query, asked")]
assert order == sorted(order), "bank: confirm, checks and save copy before the transaction"
pay = menu[menu.index("int sehPay(uint64_t base"):menu.index("}  // namespace vhbank")]
order = [pay.index(x) for x in ("kRvaReady)", "kRvaCurrencyDef)", "kRvaNewTransaction)", "kRvaFindSlots)", "kRvaMakeChange)",
                                "kRvaAddChange)", "kRvaFreeChange)", "tx + kTxChangesOff", "kRvaCommit)", "[3](tx, 1)", "kRvaFree)")]
assert order == sorted(order) and "__except (EXCEPTION_EXECUTE_HANDLER)" in pay, "bank: the game's own order of steps"
assert "writeInt64(" not in menu and "WriteProcessMemory" not in bank + pay, "bank: never write the account's number"
booked = menu[menu.index("void tickBankBooking() {\n"):menu.index("void bankDepositConfirmed(int64_t amount) {")]
assert "bank >= g_bankBooking.before + g_bankBooking.paid" in booked, "bank: success only after the read-back"
assert "guardedHud" not in bank and "0x00B7CA60" not in menu, "no HUD message (doubled the bank in Kerosene)"
assert 'risky(confirmed(described(action("Deposit to bank", [] { bankDepositConfirmed(bankAmount()); })' in menu
assert 'choice("Bank amount", &g_bankAmountIndex, names(kBankAmountNames, 12)' in menu and "if (item.value == &g_bankAmountIndex) return false;" in menu
own = menu[menu.index("void askBankAmount() {"):menu.index("void bankDepositConfirmed(int64_t amount) {")]
assert "bankDeposit" not in own.replace("vhbank", "") and "vhbank::kBankCap" in own, "typing an amount pays nothing in"
dep = menu[menu.index("void bankDepositConfirmed(int64_t amount) {"):]
dep = dep[:dep.index("\n}\n")]
assert dep.index("g_bankConfirm = {amount") < dep.index("bankDeposit(amount);"), "confirm dialog = first press"
pools = menu[menu.index("std::string readEntityPools() {"):menu.index("std::string walletBalanceText() {")]
assert "WriteProcessMemory" not in pools and "ps.site + 7 + static_cast<int64_t>(disp) != ps.global" in pools
dele = menu[menu.index("void deleteMySpawns() {"):menu.index("void spawnCopyOfMyVehicle() {")]
assert "for (auto& s : g_spawned)" in dele and 'lab(action("Delete my spawned entities"' in menu
assert menu.count("rememberSpawn(created,") == 7, "round 24: My vehicles spawn is remembered too (2026-12-19: + the library spawn without waiting; 2026-12-20: + saved people)"
print("round6 checks PASS")

# Round 7 (Control Center redesign): opaque backdrop, confirm before save-changing rows, modal order,
# workspaces, global search, launcher keys; the GUI header stays native-free.
vui = (ROOT / "menu/vice_ui.h").read_text(encoding="utf-8")
assert "constexpr uint32_t kBack = 0x05080CFF;" in vui and "R(0, 0, kRefW, kRefH, kBack);" in vui, "opaque backdrop"
for forbidden in ("natives.h", "ReadProcessMemory", "WriteProcessMemory", "VirtualQuery", "::GET_", "::SET_"):
    assert forbidden not in vui, f"vice_ui.h must stay native-free ({forbidden})"
act = menu[menu.index("void activateOption(int pageIndex, int itemIndex, int direction = 0, bool confirmedByUser = false) {"):]
act = act[:act.index("\n}\n")]
assert act.index("if (item.disabled) return;") < act.index("if (!confirmedByUser && !item.confirm.empty())") < act.index("if (item.page >= 0)")
assert "g_confirm = {true, pageIndex, itemIndex, direction, 0};" in act, "CANCEL has the focus"
for row in ('confirmed(described(action("Deposit to bank"',
            'confirmed(lab(action("Delete my spawned entities"', 'confirmed(described(action("Register as personal vehicle"',
            'confirmed(described(action("Reveal the whole map"', 'confirmed(described(action("Set relationship once"',
            'confirmed(described(action("Set Jason criminal status once"',
            'confirmed(described(action("Set Lucia criminal status once"',
            'confirmed(action("Add cash to wallet (game inventory)"'):
    assert row in menu, f"save-changing row without confirm: {row}"
back = menu[menu.index("    if (take(K_BACK)) {\n        if (g_searchActive)"):]
back = back[:back.index("    }\n}")]
order = [back.index(x) for x in ("g_searchActive", "g_hubOpen", "g_workspaceOpen", "globalSearchShown()", "g_stack.size() > 1", "setMenuOpen(false)")]
assert order == sorted(order), "ESC: field, launcher, workspace, search, page, close"
assert "else if (g_confirm.open) handleConfirmInput();" in menu
assert "case VK_MULTIPLY: return K_HUB;" in key_map and "case VK_DIVIDE: return K_SEARCH;" in key_map
assert "if (!isWorkspacePage(page)) g_workspaceOpen = false;" in menu
assert "std::lock_guard<std::mutex> lock(g_globalSearchLock);" in menu
assert "add_test(NAME viceuitest COMMAND viceuitest)" in cmake
print("round7 redesign checks PASS")

# Vehicle finder: the Hangar shows only accepted vehicles; its finder opens the Discovery Center on the validated
# vehicle candidates or accepts them all (user action only, never automatic). Model Database links to the Hangar.
assert "HIT_SCROLLBAR, HIT_VEHICLE_FINDER, HIT_VEHICLE_CLASS, HIT_PROP_IMPORT, HIT_PROP_CATEGORY,\n               HIT_CLOTH_CARD, HIT_CLOTH_CATEGORY, HIT_CLOTH_SEARCH, HIT_CLOTH_ACTION,\n               HIT_CLOTH_ADD, HIT_MINI_TAB, HIT_MINI_ROW, HIT_MINI_FULL, HIT_MINI_CLOSE, HIT_MINI_SWITCH,\n               HIT_PART, HIT_ACTIVE_CHIP, HIT_LIVE, HIT_PIN, HIT_CAT_FAMILY, HIT_CAT_CHIP, HIT_CAT_SORT, HIT_CAT_FOLD,\n               HIT_GARAGE_CARD, HIT_GARAGE_ACT, HIT_GARAGE_PICK, HIT_GARAGE_SPOT };" in menu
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
vui_h = (ROOT / "menu/vice_ui.h").read_text(encoding="utf-8")
assert "inline int wheelCursor(int cur, int steps, int shown, int count) {" in vui_h
for row in ("Calm bystanders (no shocking events)", "Infinite reserve ammo", "Kill engine (stays off)", "No gravity",
            "Clean this vehicle", "Hotwire and unlock this vehicle", "Upgrade", "Install upgrade",
            "Ground teleport distance", "Teleport forward onto the ground"):
    assert f'described(toggle("{row}"' in menu or f'described(action("{row}"' in menu or f'described(choice("{row}"' in menu, row
for row in ("Weapon damage", "Radio: skip forward"):
    assert f'lab(choice("{row}"' in menu or f'lab(action("{row}"' in menu, f"{row} stays a Lab row (not confirmed)"
# round 11: "Register as personal vehicle" lost its confirmation (user report: does not really work, changed since).
assert menu.count("Confirmed in game 2026-12-08.") >= 14
assert "moreLogWeaponDamage(read != FALSE, hash);" in menu and "void moreTickAimedDamage(Ped p) {" in menu
assert "if (g_labsEnabled && g_more.weaponMult > 0) moreTickAimedDamage(p);" in menu
assert "AUDIO::_0xBB4785FF35F169D8(" not in menu  # round 14: weapon-component native, not radio
assert menu.count('drawAtlasTile("weapon", "native_hash32", hash,') == 2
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
assert 'lab(action("Radio: skip forward", [] { moreRadioSkip(); })' in menu
assert "AUDIO::SKIP_RADIO_FORWARD();" in menu
for n in ("DOES_PLAYER_VEH_HAVE_RADIO", "GET_PLAYER_RADIO_STATION_INDEX", "IS_RADIO_RETUNING"):
    assert f"AUDIO::{n}()" in menu, n
assert "tickRadioReadback();" in menu and "g_radioReadbackAt = MISC::GET_GAME_TIMER() + 1500;" in menu
assert 'lab(choice("Weapon damage (alt native)", &g_more.altDamage' in menu
assert "if (i == 0) moreResetAltDamage();" in menu, "alt damage goes back to 1.0 when Off"
assert "if (g_more.altDamage) moreResetAltDamage();" in menu, "Labs OFF restores the alt damage"
assert "SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(me(), 1.0f)" in menu
assert "SET_VEH_RADIO_STATION" not in menu.replace("(SET_VEH_RADIO_STATION etc.) do not exist", ""), "no invented natives"
print("round 10 checks PASS")

# Round 10b: risk warnings and the remaining research candidates.
ui = (ROOT / "menu" / "vice_ui.h").read_text(encoding="utf-8")
assert "Item risky(Item i, std::string risk, std::string question = \"\")" in menu
assert "i.destructive = true;" in menu and "WARNING - can change the rest of the game: " in menu
assert "v.risk = true;" in menu and "view.risk = item.risk;" in menu and "v.risk = item.risk;" in menu
assert "v.risk ? kRed" in ui and "Warning: can change the rest of the game" in ui and "Warning - can change the rest of the game" in ui
for row in ("Register as personal vehicle", "Reveal the whole map", "Add cash to wallet (game inventory)",
            "Deposit to bank", "Set relationship once",
            "Set Jason criminal status once", "Set Lucia criminal status once"):
    i = menu.index('"' + row + '"')
    assert "risky(" in menu[max(0, i - 60):i], row + " carries the risk warning"
# player model: 64-bit key, never through the 32-bit Hash wrapper; discovery keeps the original as player model
# round 13: 0x895CEAF912BFC7FF is not SET_PLAYER_MODEL (hexm): it must never be called
assert "vh::invoke<void>(kNativeSetPlayerModel" not in menu
assert 'risky(described(action("Become the person you aim at", [] { becomeAimed(); })' in menu, "round 20: model change via _CHANGE_PLAYER_TO_PED (round 23: out of Labs)"
assert "PLAYER::SET_PLAYER_MODEL(" not in menu, "the SDK wrapper would cut the 64-bit model key to 32 bits"
assert "g_lastPlayerModel = g_swapOriginalModel ? g_swapOriginalModel : ENTITY::GET_ENTITY_MODEL(ctx.player);" in menu
assert "!PED::IS_PED_HUMAN(target)" in menu and "if (myVehicle().valid()) return notify(\"Player model: get out" in menu
assert "if (g_swapOriginalModel) playerModelRestore(true);" in menu, "Labs OFF swaps the model back"
# NPC melee, focus and interior
assert 'described(choice("NPC melee damage", &g_more.aiMelee' in menu
assert "if (i == 0) PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER();" in menu
assert 'lab(action("Focus meter: read", [] { focusReadMeter(); })' in menu
fr = menu[menu.index("void focusReadMeter()"):menu.index("void interiorReadHere()")]
assert "SET_" not in fr and "VI_CHARGE" not in fr and "VI_FILL" not in fr, "focus row only reads"
assert 'lab(action("Interior here: read id", [] { interiorReadHere(); })' in menu
print("round 10b checks PASS")

# Round 10c: emotes (scenarios in place) and interior entity sets, data from a local ragetools/vi-data copy.
import re as _re


def _joaat(t):
    h = 0
    for c in t.lower().encode("utf-8"):
        h = (h + c) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


emotes = _re.findall(r'\{"([^"]+)", "([a-z_]+)", 0x([0-9A-F]{8})u\}', menu[menu.index("const Emote kEmotes[]"):menu.index("constexpr int kEmoteCount")])
assert len(emotes) >= 20, "curated emote list"
for label, scen, h in emotes:
    assert _joaat(scen) == int(h, 16), scen + " hash is joaat(name)"
assert "TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, e.hash, 0, TRUE, 0, -1.0f, FALSE);" in menu, "script literal values"
assert "TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);" in menu
assert 'if (myVehicle().valid()) return notify("Emote: get out of the vehicle first");' in menu
assert "PED::IS_PED_USING_SCENARIO_HASH(p, e.hash)" in menu and "tickEmoteReadback();" in menu
for row in ('described(choice("Emote", &g_emoteIndex', 'described(action("Play emote"', 'described(action("Stop emote"'):  # round 24: out of Labs
    assert row in menu, row
# interior sets
assert '#include "interior_sets_data.h"' in menu
hdr = (ROOT / "menu" / "interior_sets_data.h").read_text(encoding="utf-8")
assert "credited in NOTICE.md" in hdr and "kInteriorCount = 687" in hdr
rows = _re.findall(r"\{0x([0-9A-F]{8})u, \"([^\"]*)\", \"[^\"]*\", (\d+), (\d+)\}", hdr)
assert len(rows) == 687 and [int(r[0], 16) for r in rows] == sorted(int(r[0], 16) for r in rows), "sorted for binary search"
assert sum(1 for h, n, f, c in rows if _joaat(n) == int(h, 16)) >= 686, "interior hash is joaat(MLO name)"
assert "INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(id, reinterpret_cast<Any>(&pos), reinterpret_cast<Any>(&nameHash));" in menu
assert "alignas(16) uint64_t nameHash = 0;" in menu and "alignas(16) Vector3 pos;" in menu, "Vec3V (16 bytes) and an 8-byte cell for the uint32 name hash"
assert "INTERIOR::DEACTIVATE_INTERIOR_ENTITY_SET(now, sh, TRUE);" in menu
assert "INTERIOR::ACTIVATE_INTERIOR_ENTITY_SET(now, sh, 0, TRUE);" in menu
assert "if (now != g_intScan.id || !INTERIOR::IS_VALID_INTERIOR(now))" in menu, "toggle only in the scanned interior"
i = menu.index('"Interior set: switch on/off"')
assert "risky(" in menu[max(0, i - 60):i], "interior set switch carries the risk warning"
assert 'lab(action("Interior sets: scan here"' in menu and 'lab(choice("Interior set", &g_intSetIndex' in menu
gen = (ROOT / "tools" / "gen_interior_sets.py").read_text(encoding="utf-8")
assert "credited in NOTICE.md" in gen
print("round 10c checks PASS")

# Round 11: user test report 2026-12-08 21:00-21:19.
assert "#define VH_BLOCK_LEFT_CLICK 8" in (ROOT / "sdk" / "inc" / "main.h").read_text(encoding="utf-8")
inp = (ROOT / "src" / "input.cpp").read_text(encoding="utf-8")
assert "if (vk == VK_LBUTTON && blocked(VH_BLOCK_LEFT_CLICK)) return 0;" in inp
assert "~RI_MOUSE_LEFT_BUTTON_DOWN" in inp and "RI_MOUSE_LEFT_BUTTON_UP" not in inp, "only the press is dropped, never the release"
assert "g_noLeftClickGas && !keyDownRaw(VK_RBUTTON) && myVehicle().valid()" in menu, "aiming keeps drive-by fire"
assert 'described(toggle("Left click does not accelerate", &g_noLeftClickGas)' in menu and "bool g_noLeftClickGas = true;" in menu
reg = menu[menu.index("void moreRegisterVehicle()"):menu.index("void moreHotwire()")]
assert "moreCleanVehicle()" not in reg and "kTrackerItems" not in reg, "register leaves the trackers alone"
assert "PLAYER::_0xB75562FC1AFDD722(player, v, TRUE);" in reg
assert "ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);" in menu and "tickSpawnChecks();" in menu
assert 'rememberSpawn(created, page == ANIMAL_LIBRARY_P ? "animal" : "ped", key);' in menu
assert "void sigEnsureNativeRecording()" in menu and menu.count("sigEnsureNativeRecording();") == 2
assert 'ImportRecord("object", "spawn_key64", key, name, "dictionary", 0, "")' in menu
assert 'action("Prop Library: add the dictionary\'s props"' in menu
print("round 11 checks PASS")
# Round 11b: unnamed candidates take the dictionary name (forced view refresh and dictionary reload).
assert "int refreshCandidateNames() {" in menu and "if (force) refreshCandidateNames();" in menu
assert menu.count("const int named = refreshCandidateNames();") == 2
print("round 11b checks PASS")

# Round 12: one log file per run in ViceLogs with date and time; bigger limits.
core = (ROOT / "src" / "core.cpp").read_text(encoding="utf-8")
assert 'g_log = _wfsopen(vhLogPath(L"ViceHook").c_str(), L"w", _SH_DENYNO);' in core and "ViceLogs" in core
assert 'L"%04u-%02u-%02u_%02u-%02u-%02u"' in core and "VH_API uint32_t getRunLogPath(" in core
assert 'vhLogPath(L"ViceConsole")' in (ROOT / "src" / "console.cpp").read_text(encoding="utf-8")
assert 'vhLogPath(L"ViceTrace")' in (ROOT / "src" / "trace.cpp").read_text(encoding="utf-8")
assert 'runLogPath("ViceHook_Signals")' in menu and 'runLogPath("ViceHook_Discovery")' in menu
assert "options.rotateBytes = 32ull << 20;" in menu
assert "kDiagnosticLogLimit = 16 * 1024 * 1024" in (ROOT / "menu" / "catalog_logger.h").read_text(encoding="utf-8")
print("round 12 checks PASS")

# Round 13: spawned peds/animals were invisible; made visible right after the spawn.
assert "if (!ENTITY::IS_ENTITY_VISIBLE(e)) {" in menu and "ENTITY::SET_ENTITY_VISIBLE(e, TRUE);" in menu
print("round 13 checks PASS")

# Round 14 (2026-12-09): audit against hexm + logic review.
assert "_0xBB4785FF35F169D8(" not in menu and 'described(unavailable("Radio: choose station / off")' in menu
assert 'action("Next radio track"' not in menu  # ungated duplicate of the [Lab] skip-forward row
assert 'g_pages[WEAPONS_P].items[4]' not in menu and 'pageRow(WEAPONS_P, "Weapon set")' in menu
assert "Vehicle g_vehGodApplied, g_vehInvisApplied;" in menu
assert "(v != g_vehGodApplied || !S.vehGod)) restoreVehGod();" in menu
assert "(v != g_vehInvisApplied || !S.vehInvisible)) restoreVehInvisible();" in menu
assert 'toggle("Indestructible", &S.vehGod, [](bool on) { if (!on) restoreVehGod(); })' in menu
assert "void moreRestoreVehicle(int bits) {" in menu and "g_moreApplied |= want;" in menu
assert "moreRestoreVehicle(kMoreTopSpeed | kMoreContact);" in menu
assert "std::vector<AimedDamage> g_moreAimedPeds;" in menu and "g_moreAimedPeds.clear();" in menu
mra = menu[menu.index("void moreRestoreAll() {"):menu.index("void moreLogWeaponDamage(")]
assert mra.index("_0xBD98CF676638B3A1(FALSE)") < mra.index("if (p.valid()) {"), "police restore outside the ped check"
assert "first-person view they changed" not in menu and "ViceHook_Discovery.log" not in menu and "ViceTrace.log" not in menu
assert "ViceTrace.log" not in (ROOT / "src" / "trace.cpp").read_text(encoding="utf-8")
assert "row->options.empty() ? 0 : std::clamp(g_intSetIndex" in menu
print("round 14 checks PASS")

# Round 15 (2026-12-09): Hangar sorted/filtered by the game's vehicle classes; empty Prop Library offers the import.
assert "const VehicleClassGroup kVehicleClassGroups[] = {" in menu and '{"Helicopters", "helicopter"}, {"Planes", "plane"}' in menu
# menu redesign: the classes are the chips of the family; the family comes from the class group
assert "case 0: return kVehicleFamilyOfGroup[vehicleClassGroup(record.model_class)];" in menu
assert "if (page == VEHICLE_HANGAR_P) return std::to_string(vehicleClassGroup(record.model_class));" in menu
assert "std::stable_sort(indices.begin(), indices.end()," in menu
assert "case HIT_PROP_IMPORT:  // empty Prop Library: the user adds the dictionary's props (never automatic)" in menu
assert '"ADD KNOWN PROPS FROM DICTIONARY"' in menu
cl = (ROOT / "menu" / "catalog_logger.cpp").read_text(encoding="utf-8")
for tok in ("helicopter", "plane", "sportsclassic", "trailer", "train", "utility", "commercial", "industrial", "aircraft"):
    assert f'"{tok}"' in cl[cl.index("static const std::vector<std::string> vehicle{"):cl.index("static const std::vector<std::string> ped{")], tok
for g in ("super", "sports", "sportsclassic", "muscle", "coupe", "sedan", "compact", "suv", "offroad", "pickup", "van",
          "motorcycle", "bicycle", "boat", "helicopter", "plane", "emergency", "military", "service", "utility",
          "commercial", "industrial", "truck", "bus", "trailer", "train"):
    assert f'"{g}"' in menu[menu.index("const VehicleClassGroup kVehicleClassGroups[] = {"):menu.index("constexpr int kVehicleClassGroupCount")] or \
           f'"{g}|' in menu or f'|{g}"' in menu, g
print("round 15 checks PASS")

# Round 16 (2026-12-09, from the 02:27 session logs): story message shows the value BEFORE the change;
# notify() writes each message once (helpers that return text for notify() use logForNotify).
ssc = menu[menu.index("void storySetCriminal(int character) {"):]
ssc = ssc[:ssc.index("\n}\n")]
assert "const int before = criminalFromGameTier(tier);" in ssc and ssc.index("const int before") < ssc.index("storyApplyCriminal(")
assert "kCriminalTiers[before]" in ssc and "g_story.criminal[character] >= 0 ? kCriminalTiers" not in ssc
assert "if (s != g_loggedForNotify) logLine(" in menu
assert 'logLine((std::string("ViceMenu: ") + b).c_str());\n    notify(b);' not in menu
assert 'logLine(("ViceMenu: " + text).c_str());\n    notify(text);' not in menu
for fn in ("std::string walletBalanceText() {", "std::string walletAddCash(int64_t requested) {", "std::string storyRefresh() {"):
    body = menu[menu.index(fn):]
    assert "logForNotify(" in body[:body.index("\n}\n")], fn
print("round 16 checks PASS")

# Round 16b: wallet bookings are read back later, one at a time, and refused while the two readers disagree.
wac = menu[menu.index("std::string walletAddCash(int64_t requested) {"):]
wac = wac[:wac.index("\n}\n")]
assert "g_walletBooking.until && GetTickCount64() < g_walletBooking.until" in wac
assert "cashGetter != before" in wac and wac.index("cashGetter != before") < wac.index("sehInvAddCash(")
assert "const int64_t after = readWalletBalance" not in wac and "g_walletBooking.due = now + 1500;" in wac
assert "kWalletCap - before" in wac, "the $20,000 cap stays"
assert "tickWalletBooking();\n    tickBankBooking();\n    tickArmour();\n    tickStory();" in menu
print("round 16b checks PASS")

# Round 18: workshops, panel colours, changelog, cursor after closing
theme = (ROOT / "menu/theme.h").read_text(encoding="utf-8")
hub = (ROOT / "menu/hub_ui.h").read_text(encoding="utf-8")
assert '#include "theme.h"' in hub and "vhtheme::rect(" in hub and "vhtheme::text(" in hub
assert " drawRect(" not in menu and " drawText(" not in menu, "every menu draw goes through the colour mode"
assert "enum Mode { DARK = 0, LIGHT = 1, HIGH_CONTRAST = 2 };" in theme
assert 'choice("Panel colours", &vhtheme::mode(), {"Dark", "Light", "High contrast"}' in menu
assert 'L"ViceMenu_Theme.ini"' in menu and "loadThemeAtStart();\n    captureStartValues();" in menu
assert "appendChangelogRows(g_pages[SETTINGS_P].items);" in menu and 'section("Changelog")' in menu and 'section("Goals")' in menu
assert 'L"ViceHook_Workshop.tsv"' in menu and "void buildVehicleWorkshopPage()" in menu and "void buildWeaponWorkshopPage()" in menu
assert "index != VEHICLE_WORKSHOP_P && index != WEAPON_WORKSHOP_P" in menu, "workshop rows are not saved settings"
assert "gameCodeMatches(base + wsraw::kAddPartRva, wsraw::kAddPartSig" in menu, "force fit checks the routine first"
assert "wsraw::g_disabled = 1;" in menu, "a fault switches the force fit off"
assert 'risky(lab(toggle("Fit without the kit check (any part)"' in menu
assert "tickWorkshop(g_stack.empty() ? MAIN : g_stack.back());" in main_loop
assert "undoCursorShow(cursorShows);" in overlay and "setCursorVisible(" not in overlay, "closing undoes exactly the menu's ShowCursor calls"
assert "nudgeCursor();" in overlay and "hideLeftoverCursor(owner, cursorWasVisible)" in overlay
assert "g_gameCursorWish.store(show ? 1 : 0" in input_cpp
print("round 18 checks PASS")

# Round 19 (2026-12-11): People Nearby + Bodyguards (Cookie Trainer / Kerosene template), impact effects, undo teleport.
assert '"HOME", "ME", "INVENTORY", "VEHICLE", "TRAVEL", "PEOPLE", "WORLD", "MODS", "RESEARCH", "SETTINGS"' in menu
assert "{NEARBY_P, CROWD_P, GUARDS_P, NPC_LIBRARY_P}" in menu and "{0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};" in menu
people = menu[menu.index("// ===================================================================== People and bodyguards (round 19)"):menu.index("std::string hexCells(")]
assert "void nearbyListOf(" in people and "prepareBuffer(BufferInit::Zero)" in people and "processEntity" not in people, \
    "the People scan reuses the guarded buffer but never feeds the discovery catalog"
assert "if (raw.fault) return;" in people and "if (stats.changedBeyondExpected) return;" in people
assert "e == self || e == other" in people and "PED::IS_PED_A_PLAYER(e)" in people, "never you, the other character or a player"
guards = (ROOT / "menu" / "guards.inc").read_text(encoding="utf-8")
assert 'joaat("COP")' in guards and guards.count("if (policePed(p)) {") == 2, "police are never recruited"
assert "    tickFreezeAi(self, now);  // Freeze world AI left Labs 2026-12-20" in people, "Freeze world AI out of Labs 2026-12-20"
assert "if (!g_impactMode) return;  // confirmed in game 2026-12-11" in people, "round 23: impact effects out of Labs"
assert "distanceBetween(at, mc) < 3.f" in people, "explosions/fire never at arm's length"
assert "e != p && e != myVehicle() && e != otherCharacter()" in people, "delete gun never deletes you, your car or the other character"
assert "0xAEF704E212175383ull" in people and "START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, -1, me(), 7)" in people
assert "g_undoSpot = ENTITY::GET_ENTITY_COORDS(e, FALSE);" in menu and 'action("Undo last teleport"' in menu
assert "index != PEOPLE_P && index != SQUAD_P" in menu, "people pages are never saved/restored"
assert "tickPeople(g_stack.empty() ? MAIN : g_stack.back());" in menu and "tickImpact();" in menu
assert '"Remove the selected person from the world?", true' in people, "delete asks first"
assert "    peopleLabsOff();\n" in menu and "void peopleLabsOff() {" in people, "Labs OFF calms the riot and stops impact effects"
print("round 19 checks PASS")

# ---- Round 20 (2026-12-11): rows seen in other trainers --------------------------------------------------------
r20 = menu[menu.index("// ===================================================================== Round 20 (2026-12-11)"):menu.index("std::string hexCells(const uint64_t* cells")]
# every new row is a Lab row; the save-changing ones are risky as well
for row in ('described(toggle("Freecam", &g_freecam', 'described(toggle("Ghost observer", &g_ghost', 'lab(choice("Wide field of view", &g_wideFov',
            'described(action("Auto-drive to the waypoint"', 'described(action("Auto-drive: cruise around"', 'described(action("Stop auto-drive"',
            'risky(described(action("Become the person you aim at"', 'risky(lab(action("Hulk form (Kyle\'s monster)"',
            'described(action("Back to my character"', 'described(action("Shockwave now"', 'described(toggle("Stomp on landing"',
            'described(choice("Body fat", &g_bodyFat', 'described(choice("Body muscle", &g_bodyMuscle', 'described(action("Body shape: back to own"',
            'risky(lab(action("Force mission fail"', 'described(toggle("Mark the selected person on the map"',
            'described(toggle("Mark bodyguards on the map"'):
    assert row in menu, row
assert menu.count('described(choice(std::string("Shape: ") + kBodyGroups[') == 6
# wiring: one tick, Labs OFF puts everything back, camera states are never saved
assert "        tickImpact();\n        tickRound20();\n" in menu
assert "    peopleLabsOff();\n    round20LabsOff();\n" in menu
assert "if (item.flag == &g_freecam || item.flag == &g_ghost) return false;" in menu
off = r20[r20.index("void round20LabsOff() {"):]
assert "criminalHoldRelease()" not in off, "round 23: the criminal status hold is no longer a Lab row, Labs OFF keeps it"
for call in ("fovRelease()", "driveStop(nullptr)",
             "backToStoryCharacter(true)"):
    assert call in off, "Labs OFF: " + call
# camera: verified within 0.4 s or the next type / no-clip; render off and focus cleared on exit
assert "g_camVerifyAt = GetTickCount64() + 400;" in r20 and "if (!freecamTryNext()) freecamNoclip();" in r20
stop = r20[r20.index("void freecamStop(const char* why) {"):r20.index("void ghostSet(bool on) {")]
assert "CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);" in stop and "STREAMING::CLEAR_FOCUS();" in stop
assert "placeAt(p, g_camStart);" in stop, "no-clip freecam puts you back without touching Undo teleport"
assert "if (g_open) return;  // the keyboard belongs to the menu" in r20
# auto-drive: Cookie's arguments, driver's seat only, W/S takes over
assert "TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), v, g_driveDest, mps, style, 0, 0, 15.f, 0.f);" in r20  # round 41: the road node nearest the waypoint
assert "TASK::TASK_VEHICLE_DRIVE_WANDER(me(), v, mps, static_cast<Hash>(style), FALSE);" in r20
assert "VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()" in r20
assert "const int kDriveStyles[] = {786468, 786603, 1074528293, 2883621};" in r20
# mission fail switches the damage locks off first
fail = r20[r20.index("void forceMissionFail() {"):]
fail = fail[:fail.index("\n}\n")]
assert fail.index("S.god = false") < fail.index("SET_ENTITY_HEALTH(p, 0")
# criminal hold keeps the old values once and gives them back
assert "if (!g_crimSaved[c].saved)" in r20 and "PLAYER::_0x4FA3A918D3A62600(s.hash, s.score);" in r20
assert "kNativeTemperCondition = 0x8E7E5529D775CC9Full" in r20
# throws never touch you, your car, the other character, players, guards or animals
thr = r20[r20.index("bool throwable(const Entity& e) {"):r20.index("void throwEntity(")]
for cond in ("e == me()", "e == myVehicle()", "e == otherCharacter()", "!PED::IS_PED_A_PLAYER(e)", "!isGuard(e)", "PED::IS_PED_HUMAN(e)"):
    assert cond in thr, cond
assert "kNativeTaskKnockedOut = 0xF5B6A5D706FBD80Full" in r20
# model change: 64-bit key through spawnPed, never the misnamed 0x895CEAF912BFC7FF; the story ped is kept, not deleted
assert "kNativeChangePlayerToPed = 0x0AB768C90340657Cull" in r20 and "0x895CEAF912BFC7FF" not in r20
assert "kKyleMonsterKey = 0x4C602B0FD4B9212Bull" in menu
dp = r20[r20.index("void deletePed(Ped p) {"):r20.index("void becomeModel(")]
assert "p == me() || p == g_bodyOriginal" in dp, "the story character is never deleted"
assert "tickBodyChange();  // also with Labs OFF" in r20
# body shape: build and code bytes checked before any call; SEH around both game calls; Jason / Lucia only
bu = r20[r20.index("bool bodyUsable() {"):r20.index("void bodyFault(")]
assert "!vhcompat::known()" in bu and bu.count("gameCodeMatches(") == 3
assert "__try { *out = reinterpret_cast<bodyraw::EntityFn>(fn)(ecs); return 0; }" in r20
assert "__try { reinterpret_cast<bodyraw::SetFn>(fn)(store, id, value); return 0; }" in r20
assert "if (!p.valid() || transformed()) return -1;" in r20
assert "n > 4096" in r20, "the control list read is bounded"
assert r20.count("{0x") >= 36 and "kBodyDof = 0x2DEEFADDu" in r20
assert "KLVS and Z-ROX" in r20, "credits for the body-shape method"
# blips: removed by pointer cell, pinned with the scripts' hash
assert "alignas(16) uint64_t cell[2]" in r20 and "static_cast<int>(0x48C76438u)" in r20
print("round 20 checks PASS")

# ---- Round 20 review: section headings, unblocked freecam keys, dashboard -------------------------------------
assert "Item section(std::string l) { Item i; i.label = std::move(l); i.header = true; return i; }" in menu
assert "if (it.header) return 0;" in menu and "if (item.header) return;  // a heading has no hit region" in menu
assert "cur = skipHeadings(page, cur, dir ? dir : 1);" in menu and "if (count > 0) cur = skipHeadings(page, cur, 1);" in menu
assert "if (it.header || rdMissing(it)) continue;" in menu and "if (leaf.header) return;" in menu, "search never lists a heading"
fm = menu[menu.index("void freecamMove(float dt) {"):menu.index("void tickCamera() {")]
assert "keyDown(" not in fm and fm.count("keyHeld(") >= 12, "freecam keys read past the keyboard block it sets"
for title in ("Health and protection", "Movement and powers", "Characters", "Emotes", "Body shape", "Camera", "Auto-drive",
              "Fuel and nitrous", "Wanted level", "Places", "Interiors", "Saved settings", "Changelog", "Goals"):
    assert 'section("%s")' % title in menu, title
assert '{"PN", "People Nearby", "People", PEOPLE_P}' in menu and '{"W", "World & Traffic"' not in menu, "no duplicate W badge"
assert 'described(toggle("Keep the tank full (refill)", &g_labs.fuel)' in menu, "two rows were both called Infinite fuel"
ui = open(ROOT / "menu" / "vice_ui.h", encoding="utf-8").read()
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
_shown = menu[:menu.index("kRenamedRows[]")] + menu[menu.index("kRenamedRows[]"):].split("};", 1)[1] + ui  # old names stay in the alias list
bad = [s for s in _re.findall(r'"((?:[^"\\]|\\.)*)"', _shown) if uk.search(s)]
assert not bad, f"US spelling in UI text: {bad[:5]}"
# Saved settings of renamed rows still load.
assert '{"Infinite body armor  [Lab]", "Infinite body armour"}' in menu
assert '{"Infinite fuel  [Lab]", "Keep the tank full (refill)"}' in menu
print("round 21 checks PASS")

# ---- round 22: Freeze world AI (people and their cars around you, released on OFF and Labs OFF)
fz = menu[menu.index("// ---- Freeze world AI (round 22)"):menu.index("void tickPeople(int activePage) {")]
assert "FREEZE_ENTITY_POSITION(p, TRUE)" in fz and "SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE)" in fz
assert "TASK::TASK_STAND_STILL(p, -1)" in fz and "ENTITY::FREEZE_ENTITY_POSITION(v, TRUE)" in fz
assert "v == myVehicle()" in fz and "isGuard(" in fz and "PED::IS_PED_A_PLAYER(driver)" in fz, "never you, your car, guards"
assert "kFreezeAiMax" in fz and "ENTITY::FREEZE_ENTITY_POSITION(p, FALSE)" in fz and "ENTITY::FREEZE_ENTITY_POSITION(v, FALSE)" in fz
assert "tickFreezeAi(self, now);" in menu
assert 'risky(described(toggle("Freeze world AI", &g_freezeAi' in menu, "Freeze world AI is a risky row (out of Labs 2026-12-20)"
lo = menu[menu.index("void peopleLabsOff() {"):menu.index("void undoTeleport() {")]
assert "freezeAiRelease();" not in lo, "Freeze world AI left Labs 2026-12-20: Labs OFF leaves it on"
print("round 22 checks PASS")

# Rebrand 2026-12-11: VINCØ, a ViceHook inspired Modmenu; Credits & Legal page with the rights notice and the
# free-software / no-sale disclaimer; the MIT notice of ViceHook stays credited.
vice_ui = (ROOT / "menu/vice_ui.h").read_text(encoding="utf-8")
assert 'kBrandName = "VINC\\xC3\\x98"' in vice_ui and '"a ViceHook inspired Modmenu"' in vice_ui
assert '"VICEHOOK"' not in vice_ui, "header shows the new brand"
assert 'createTexture("VINCO_Logo.png")' in menu and "frame.logo = logo >= 0;" in menu
assert "case CREDITS_P:" in _parents and "case THANKS_P:" in _parents, "credits: SETTINGS > About"
assert 'g_pages[CREDITS_P] = {"Credits & Legal"' in menu and "index != CREDITS_P" in menu
for needle in ("ViceHook - Ethan Aldrich (MIT)", "ScriptHook VI NativeDB - modpapi (CC BY 4.0)", "MinHook - Tsuda Kageyu",
               "All rights to the game belong to Rockstar Games", "Section 106 UrhG", "Section 108a UrhG",
               "Directive 2004/48/EC", "Free of charge - no sale, no paid access"):
    assert needle in menu, needle
assert (ROOT / "assets/brand/VINCO_Logo.png").is_file()
print("rebrand contract ok")

# Special Thanks page (2026-12-11), HOME group, never saved/restored.
assert 'g_pages[THANKS_P] = {"Special Thanks"' in menu and "index != THANKS_P" in menu
assert "To cyberleak" in menu and "To all the keyboard pirates out there" in menu
print("thanks page ok")

# ---- Round 23 (2026-12-11): the user's test list --------------------------------------------------------------
for row in ('described(toggle("Infinite underwater breath", &g_infiniteBreath)', 'described(action("Clean player (blood, dirt, wet, sweat)"',
            'described(toggle("Explosive ammo cheat (game\'s own)"', 'described(toggle("Fire ammo cheat (game\'s own)"',
            'described(choice("Impact effect", &g_impactMode', 'described(toggle("Return on arrest or death", &g_bodyAutoReturn)'):
    assert row in menu, "round 23 out of Labs: " + row
assert "g_labs.breath" not in menu and "void peopleLabsOff() {\n    g_impactMode = 0;" not in menu
assert "if (!g_crimHold) return;" in menu
# breath is applied before the Labs gate, focus only with Labs ON
slow = menu[menu.index("if (g_infiniteBreath && me().valid())"):]
assert slow.index("if (g_infiniteBreath") < slow.index("if (!g_labsEnabled) return;")
assert "if (g_infiniteFocus && me().valid()) focusFill();" in menu, "round 24: out of Labs"
assert 'described(toggle("Infinite focus", &g_infiniteFocus)' in menu and "PLAYER::_0x74C5D2DAF356C98E(p, slot, 1.0f);" in menu
# arrest / death return only with the option
assert "if (g_bodyAutoReturn && vh::invoke<int>(0xBA0129776F5F60C5ull, p) != 0)" in menu
assert "if (g_bodyAutoReturn && ENTITY::IS_ENTITY_DEAD(p))" in menu
# weapon set: since 2026-12-13 given the game's way (giveWeapon), the cheat collection is ignored for the player
assert 'described(action("Give selected weapon set", [] { giveWeaponSet(); })' in menu and "giveWeaponSetGame(set)" in menu
# shockwave: the counts are in the message
assert "Shockwave: %d thrown (scan found %d people, %d vehicles; %d in range)%s" in menu
# character replacer: Lab + risky, Labs-gated tick, retry pause, known Kyle key rule
assert 'risky(lab(choice("Character replacer: Jason", &g_replaceWith[0]' in menu
assert 'risky(lab(choice("Character replacer: Lucia", &g_replaceWith[1]' in menu
assert "if (g_labsEnabled) tickCharacterReplace();" in menu and "g_replaceBlockedUntil = now + 60000;" in menu
assert '{"Mandy", "cs_mandy", 0x95460BFDB3907738ull}' in menu
assert 'described(unavailable("Character height")' in menu
print("round 23 checks PASS")

# ---- Round 24 (2026-12-11): phone guard, aim memory, Hulk undo, My vehicles ------------------------------------
from pathlib import Path as _P
_sdk = (_P(__file__).resolve().parent.parent / "sdk" / "inc" / "main.h").read_text(encoding="utf-8")
assert "VH_API void blockGameKey(int vk);" in _sdk and "#define VH_BLOCK_PAD_DPAD_UP 16" in _sdk
_inp = (_P(__file__).resolve().parent.parent / "src" / "input.cpp").read_text(encoding="utf-8")
assert "if (keyBlocked(vk)) return 0;" in _inp and "g_keyMaskNext[i] = 0;" in _inp, "per-key block lapses each frame"
assert 'described(toggle("Block the phone while borrowed", &g_phoneGuard)' in menu and "bool g_phoneGuard = true;" in menu
guard = menu[menu.index("void tickPhoneGuard() {"):]
guard = guard[:guard.index("\n}\n")]
assert "if (!g_phoneGuard || !transformed()) return;" in guard and "blockGameKey(vk)" in guard
assert "blockGameInput(VH_BLOCK_PAD_DPAD_UP)" in guard
assert "    tickPhoneGuard();\n    tickAimMemory();" in menu, "per frame in tickHeld"
assert 'if (name == "dpadup") keys = line.substr(eq + 1);' in menu and 'keys = vodka ? "Up" : "Up, 1";' in menu
assert "now - g_lastAimedAt <= 30000" in menu and "if (now < g_aimNextLook || g_open) return;" in menu
assert 'described(action("Hulk form: undo", [] { backToStoryCharacter(false); })' in menu
assert 'described(choice("Emote", &g_emoteIndex' in menu and 'described(choice("Shockwave radius"' in menu
assert "Works in game 2026-12-11 (Jason as Mandy), but" in menu
assert 'described(choice("My vehicle", &g_myVehIndex' in menu and 'lab(toggle("Auto-add my vehicles", &g_myVehAuto)' in menu
assert "if (!g_myVehAuto || !g_labsEnabled) return;" in menu and 'myVehiclesAddCurrent("registered", true);' in menu
assert "if (item.value == &g_myVehIndex) return false;" in menu
print("round 24 checks PASS")
assert '"HOW TO USE: aim at the person (right mouse button), then open the menu with F4 and pick this row' in menu, "round 24: how-to note on Become the person"
print("round 24 how-to note ok")

# ---- Clothing Library (2026-12-11) ------------------------------------------------------------------------------
_root = _P(__file__).resolve().parent.parent
assert 'g_pages[CLOTHING_LIBRARY_P] = {"Clothing Library"' in menu and "page == CLOTHING_LIBRARY_P ||" in menu
assert "drawClothingLibrary();" in menu and 'menuFile(L"ViceHook_Clothing.tsv")' in menu
assert 'drawAtlasTile("clothing", "native_hash32", hash, vhui::cardImageRect(r))' in menu
assert 't == "clothing"' in (_root / "menu" / "thumb_atlas.h").read_text(encoding="utf-8")
assert "pitch < 30.f ? 10.5f : 12.5f" in (_root / "menu" / "vice_ui.h").read_text(encoding="utf-8"), "long category lists fit"
assert "install(FILES ViceHook_Clothing.tsv DESTINATION bin)" in (_root / "CMakeLists.txt").read_text(encoding="utf-8")
_ctsv = _root / "ViceHook_Clothing.tsv"
# Public checkout: the clothing list is local data (vi-data) and may be absent; then the menu shows an empty library.
_rows = [l.split("\t") for l in _ctsv.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")] if _ctsv.exists() else [
    ["0x00000000", c, "-", "-", "-", "0", ""] for c in ("Glasses", "Crop tops", "Tank tops", "Shoes", "Hats & caps", "Earrings")] * 700
if not _ctsv.exists():
    _rows = [[("0x%08X" % i)] + r[1:] for i, r in enumerate(_rows)]
assert len(_rows) > 4000 and all(len(r) == 7 and r[0].startswith("0x") and len(r[0]) == 10 for r in _rows)
_cats = {r[1] for r in _rows}
for _c in ("Glasses", "Crop tops", "Tank tops", "Shoes", "Hats & caps", "Earrings"):
    assert _c in _cats, _c
assert len({r[0] for r in _rows}) == len(_rows), "one row per item id"
print("clothing library checks PASS (%d items, %d categories)" % (len(_rows), len(_cats)))

# round 25 (2026-12-12): Home tabs, guards hold ground, select everyone nearby
assert "    {{MAIN},\n" in menu and "case CHANGELOG_P: return SET_ABOUT_P;" in _parents, "credits and changelog under SETTINGS > About"
_g = guards[guards.index("void guardHoldGround(const Ped& g) {"):]
_g = _g[:_g.index("\n}\n")]
assert "SET_PED_FLEE_ATTRIBUTES(g, 0, FALSE)" in _g and "guardCombatStyle(g);" in _g
assert "COMBAT_ATTRIBUTES(g, 46" not in guards, "GTA V attribute numbers mean other things in VI"
assert "if (!fighting) guardHoldGround(g);" in guards and "if (g_guardsStand) guardCombatStyle(i.ped);" in guards, "style put back"
assert 'toggle("Stand your ground (no fleeing)", &g_guardsStand' in menu
assert 'toggle("Select everyone nearby", &g_peopleSelectAll' in menu
assert "if (g_peopleSelectAll) return crowd(name.c_str(), f);" in menu
print("round 25 checks PASS")

# round 26 (2026-12-12): People Nearby + Bodyguards out of Labs (Freeze world AI stays a Lab row)
_pp = menu[menu.index("void buildPeoplePages() {"):menu.index("g_pages[SQUAD_P] = ")]
assert _pp.count("lab(") == 3 and 'risky(described(toggle("Freeze world AI"' in _pp and 'described(choice("Freeze world AI radius"' in _pp
assert "if (!g_markSelected && !g_markGuards) {" in menu
print("round 26 checks PASS")
assert 'note("Clothing pictures - viced.gg and GTA Fits"' in menu, "clothing picture sources are credited"
print("clothing credit checks PASS")

# wardrobe (2026-12-12): ADD TO WARDROBE [Lab] through the build-checked add-items call
_w = menu[menu.index("void wardrobeAdd(const ClothingItem& c) {"):]
_w = _w[:_w.index("\n}\n")]
assert "gameCodeMatches(base + kRvaInvAddItems, kInvAddItemsBytes" in _w and "localInventory(\"Wardrobe\"" in _w
assert "if (before > 0) return" in _w and "bodyWho()" in _w and "c.who != me_" in _w, "never twice, only for its character"
assert "sehInvAddItem(reinterpret_cast<InvAddItemsFn>(base + kRvaInvAddItems), inner, &result, c.hash, 1)" in _w
assert "add.clickable = g_labsEnabled;" in menu and "if (g_labsEnabled && g_clothSelection >= 0" in menu, "Lab only"
assert "now - g_wardrobeArmedAt > 4000" in menu, "two clicks"
assert "    tickWardrobeCheck();\n" in menu
print("wardrobe checks PASS")

_core = (_P(__file__).resolve().parent.parent / "src" / "core.cpp").read_text(encoding="utf-8")
# 2026-12-19: another script thread may take over only after 1 s without any tick (the elected one ended in the pause menu).
assert "if (g_chosen < 0 || now - g_lastTickMs < 33) return;" in _core and "if (thread <= 0 || now - g_lastTickMs < 1000) return;" in _core, "pause tick only on the elected thread, throttled"
print("pause tick checks PASS")

_an = menu[menu.index("void tickAnimalsIgnore(ULONGLONG now) {"):]
_an = _an[:_an.index("\n}\n")]
assert "PED::IS_PED_HUMAN(p) || isGuard(p)" in _an and "g_labsEnabled" in _an, "animals only, never guards, Lab"
assert 'lab(toggle("Animals ignore me (hunting)", &g_animalsIgnore, [](bool on) { if (!on) animalsIgnoreRelease(); })' in menu
print("animals ignore checks PASS")

# 2026-12-14: the velocity push was replaced by the game's move-speed multiplier (round 29 checks below).
assert "static const bool hasMul = nativeExists(0x80F03F9F84F9BF26ull) != FALSE;" in menu
print("fast run checks PASS")

assert 'risky(lab(toggle("Freeze mission timers", &g_freezeTimers' in menu and "if (item.flag == &g_freezeTimers) return false;" in menu
assert "VH_API BOOL setScriptClockFrozen(BOOL frozen)" in _core and "timer->second = reinterpret_cast<void*>(g_origGameTimer);" in _core
assert "if (!frozen && g_timerWasFrozen) g_timerOffset = real - g_timerFrozenAt.load();" in _core, "release without a jump"
print("timer freeze checks PASS")

# 2026-12-13: features ported from ViceHook 0.7.0-0.9.0 (menu/upstream_features.inc).
_root = _P(__file__).resolve().parent.parent
_inc = (_root / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
assert '#include "upstream_features.inc"\n\n}  // namespace' in menu, "inc inside the menu's namespace"
for fn in ("rebuildPositionsPage", "buildLandmarksPage", "rebuildPropEditorPage", "rebuildSavedCarsPage",
           "buildWeaponGivePage", "rebuildKeysPage", "buildAboutPage", "tickSettingsWatch", "textEditKey"):
    assert f"void {fn}(" in _inc or f"bool {fn}(" in _inc, fn
assert 'vhExport<GiveWeaponFn>("giveWeapon")' in _inc and 'vhExport<GetPartsFn>("getVehicleParts")' in _inc, "new exports looked up at run time"
assert "if (!g_allowLibrarySpawn) return notify(" in _inc.split("void propLoadSet()")[1].split("\n}")[0], "prop sets need the spawn switch"
assert "for (auto& pressed : g_pressed) InterlockedExchange(&pressed, 0);" in menu, "#18: presses during a long action"
assert "if (counted && run >= kFaultCutoff) return g_ret;" in _core, "fault cutoff"
assert "memcpy(r, nativeCallUncounted(), sizeof(r));" in (_root / "src" / "console.cpp").read_text(encoding="utf-8")
assert "VH_API BOOL giveWeapon(Ped ped, uint32_t weaponKey) {" in (_root / "src" / "spawn.cpp").read_text(encoding="utf-8")
assert "src/vehparts.cpp" in (_root / "CMakeLists.txt").read_text(encoding="utf-8")
assert "g_bodyGameFlags ? FALSE : TRUE" in menu and 'lab(toggle("Use the game\'s own switch flags", &g_bodyGameFlags)' in menu
assert "if (vk == VK_F4) return \"F4 opens the menu\";" in _inc
print("upstream 0.9 import checks PASS")
assert "lh::Host g_lua(g_luaGame);" in _inc and "g_lua.loadAll(menuFile(L\"scripts\").wstring())" in _inc, "Lua mods"
assert "menu/luahost.cpp" in (_root / "CMakeLists.txt").read_text(encoding="utf-8") and "URL_HASH SHA256=9fbf5e28" in (_root / "CMakeLists.txt").read_text(encoding="utf-8")
print("lua mods checks PASS")
_input = (_root / "src" / "input.cpp").read_text(encoding="utf-8")
assert "hkSdlButton" in _input and "hkSdlAxis" in _input and "sdlFind(GetTickCount64());" in _input, "SDL 3 pads (larp)"
assert "F before = *original;" in _input, "hook stores the original before enabling"
assert "kSdlUp && blocked(VH_BLOCK_PAD_DPAD_UP)" in _input, "phone key block also for SDL pads"
print("sdl pads checks PASS")
_inc2 = (_root / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
assert "int giveWeaponSetGame(int set) {" in _inc2 and "_GIVE_WEAPON_COLLECTION_TO_PED(me()" not in menu, "player sets via giveWeapon"
assert 'link("Saved Positions (named, kept on disk)", POSITIONS_P)' in menu and '"Save position "' not in menu, "old slots gone"
assert "void wardrobeAddAllShown()" in menu and "HIT_CLOTH_ADD, 1, true}" in menu and "if (it->arg == 1) {" in menu, "add all shown"
assert '{"25 mph", "35 mph", "50 mph", "60 mph", "80 mph"}' in menu and '"%.0f mph"' in menu, "mph"
print("round 28 checks PASS")

# ---- round 29 (2026-12-14) -----------------------------------------------------------------------------------------
_held = menu[menu.index("void tickHeld() {"):]
_held = _held[:_held.index("    if (S.noclip) tickNoclip();")]
assert "TASK::_0x80F03F9F84F9BF26(kRates[S.runRate], FALSE)" in _held, "fast run uses the game's move-speed multiplier"
assert "    tickRun(p);\n" in _held and "SET_ENTITY_VELOCITY" not in _held, "the push lives in run.inc"
assert 'described(toggle("Run indoors (apartments)", &g_runIndoors, [](bool on) { if (!on) runIndoorsRelease(); })' in menu
assert "_UNNAMED::_0x4670BDA1B8A2937B()" in menu, "Fast run OFF resets the multiplier"
assert "alignas(16) float found[4]" in menu, "ground probe: the native writes 16-byte vectors"
assert "if (groundZ(d, &z)) {" in menu and "HAS_COLLISION_LOADED_AROUND_ENTITY(e)" in menu, "teleport settles on loaded ground"
_cm = (_root / "CMakeLists.txt").read_text(encoding="utf-8")
assert 'if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ViceHook_ModelNames.tsv")' in _cm and "assets/brand/VINCO_Logo.png" in _cm
print("round 29 checks PASS")
_sw = menu[menu.index("void sweepProps(const ScanContext& ctx) {"):]
_sw = _sw[:_sw.index("\n}\n")]
assert "processEntity(e, vhdiscovery::ExpectedKind::Any, ctx, \"sweep\", nullptr)" in _sw and "std::min(40.f, ctx.policy.maxDistance)" in _sw
assert "if (g_propSweep && g_labsEnabled) sweepProps(ctx);" in menu, "prop sweep runs in the scan, Labs only"
assert 'lab(toggle("Prop sweep (find props without aiming)", &g_propSweep)' in menu
print("prop sweep checks PASS")
# garage experiment (2026-12-14): Lab + risky, code bytes checked, save backed up before any write
assert 'described(action("Garage: list garages and cars"' in menu
_gc = menu[menu.index("void garageCopyToFreeSpot() {"):]
_gc = _gc[:_gc.index("\n}\n")]
assert _gc.index("ready(") < _gc.index("backUpSaves(") < _gc.index("sehAddItem("), "checks, then backup, then write"
assert "gameCodeMatches(base + sg.rva, sg.b, 12)" in menu
print("garage experiment checks PASS")

# Mini bar (2026-12-16): optional second design; the full-screen menu stays the default, and every row is a real row.
import re as _re
assert "int g_panelStyle = 0;" in menu and "bool g_miniPlay = true;" in menu, "full screen stays the default, the bar lets you play on"
assert 'choice("Panel style", &g_panelStyle, {"Full screen", "Mini bar (left)"}' in menu
assert "if (miniShown()) {" in menu and "drawHubChrome(activePage);" in menu, "both designs are drawn"
_rows = _re.findall(r'\{(\w+_P), "([^"]+)", (?:nullptr|"([^"]*)")\}', mini)
assert "g_miniFull" not in menu + mini, "one state only: the style switches at once"
assert "bool miniShown() { return g_panelStyle == 1; }" in mini and "overlaySetMouseMode(!miniPlayThrough());" in mini
assert "case HIT_MINI_SWITCH:" in menu and "setPanelStyle(1);" in menu and "kinds.mini = HIT_MINI_SWITCH;" in menu
assert "from the next F4" not in menu and "for the next start" not in menu, "no setting waits for a restart"
assert "[](int) { driveRetune(); }" in menu and "loadSettingsNow();" in menu
assert len(_rows) == 48, f"6 tabs of 8 rows, found {len(_rows)}"
for _page, _label, _short in _rows:
    assert f'("{_label}"' in menu, f"mini bar row '{_label}' is not a row of the menu"
    assert len(_short or _label) <= 34, f"mini bar text too long: {_label}"
print("mini bar checks PASS")

# Body armour (round 31): armour exists only with a vest on; never report "filled" without reading it back.
arm = (ROOT / "menu" / "armour.inc").read_text(encoding="utf-8")
assert "Labs: armour filled" not in menu and "armourStart(false)" in menu and "armourKeep(me())" in menu
for h in set(re.findall(r"0x([0-9A-F]{16})ull", arm)):
    assert "0x" + h + "ull" in (ROOT / "sdk/inc/natives.h").read_text(encoding="utf-8"), f"armour native {h} not in the SDK"
assert arm.count("__except (EXCEPTION_EXECUTE_HANDLER)") == 3, "every direct game call is guarded"
_tick = arm[arm.index("void tickArmour() {"):arm.index("void armourAuto(bool)")]
assert _tick.index("maximum(p) > 0.f") < _tick.index("case kProfile:") < _tick.index("case kLoading:") < _tick.index("case kOwning:")
assert "kVestMale = 0x63EEBFA8u, kVestFemale = 0xAA9DECEFu" in arm
print("armour checks PASS")

# ---- round 32 (2026-12-16): running, riot levels, civil war, 20 guards, body shape cost ------------------------------
run = (ROOT / "menu" / "run.inc").read_text(encoding="utf-8")
riot = (ROOT / "menu" / "riot.inc").read_text(encoding="utf-8")
guards = (ROOT / "menu" / "guards.inc").read_text(encoding="utf-8")
sdk = (ROOT / "sdk/inc/natives.h").read_text(encoding="utf-8")
for h in set(re.findall(r"0x([0-9A-F]{16})ull\)", run + riot)):
    assert "0x" + h + "ull" in sdk, f"native {h} not in the SDK"
assert "g_labsEnabled" not in run and "PED::_0x213B0A1D34B279B2(p)" in run and "PED::_0xE15FC0E50D632A34(me())" in run
assert "kRunMaxForce = 70.f" in run and "IS_PED_RAGDOLL" in run and "IS_PED_SWIMMING" in run, "the push is capped and only for the ground"
# people the menu creates for the war: known models, removed on OFF, Labs OFF and far away, never saved as a setting
_names = (ROOT / "ViceHook_ModelNames.tsv").read_text(encoding="utf-8")
for key, name in re.findall(r"\{0x([0-9A-F]{16})ull, \d\},  // (\w+)", riot):
    assert name in _names and key in _names.upper(), f"war model {name}"
assert riot.count("stopFighting();") == 2 and "distanceBetween(ENTITY::GET_ENTITY_COORDS(t.ped, FALSE), at) > 130.f" in riot
assert "if (known || isGuard(p) || !PED::IS_PED_HUMAN(p)) continue;" in riot, "bodyguards never fight for a side"
assert 'risky(lab(toggle("Civil war", &g_war' in menu and "if (!g_war) return;" in menu and "g_rioters" not in menu
assert "if (item.flag && *item.flag) confirmedByUser = true;" in menu, "OFF asks nothing"
# bodyguards: one limit, the game's group gets seven at most
assert "kMaxGuards = 20;" in guards and "if (members >= kGroupGuards) return;" in guards and ">= 7" not in guards
assert '{"1", "2", "3", "5", "7", "10", "15", "20"}' in menu and "const int want[] = {1, 2, 3, 5, 7, 10, 15, 20};" in guards
# body shape: no system call per read, the control list is looked up once per store, time budget
_body = menu[menu.index("bool sehPeek(uint64_t address"):menu.index("void bodyShapeReset() {")]
assert "copyGameMemory(" not in _body.split("bool bodyPeek", 1)[1] and "g_bodySlotsOf.store != store" in _body and "took * 20" in _body
# confirmed in game 2026-12-16: out of Labs, kept by Labs OFF
for row in ('toggle("Allow six stars"', 'toggle("Stomp on landing"', 'toggle("Keep the tank full (refill)"', 'choice("Nitrous capacity"',
            'toggle("Infinite nitro (needs a nitro kit)"'):
    assert "described(" + row in menu, row
_off = menu[menu.index("void round20LabsOff() {"):]
assert "g_stompLanding = false" not in _off[:_off.index("\n}\n")] and "g_labs.nitro = nitro;" in menu
assert "    tickThrows();  // Shockwave and Stomp" in menu and "tickTopSpeed();" in menu and "lightningStrike(); })" in menu
print("round 32 checks PASS")

# ---- round 33 (2026-12-17): riot and war rework, requests without waiting, confirmed rows ------------------------------
_think = riot[riot.index("void thinkFighter("):riot.index("// ---- Civil war\n")]
assert "if (!tooFar && !idle && !longFight) return;" in _think and riot.count("TASK::TASK_COMBAT_PED(") == 1, "a fight is not interrupted"
assert "done < 4" in riot and "return;  // the scan is enough work for one frame" in riot, "a few people per frame"
assert "if (frame == s_frame) return;" in riot and "tickPendingTroop();\n    if (!(g_war" in riot, "a late troop is taken back after the end"
assert "spawnPersonSoon(key, spot, heading)" in riot and "giveWeaponSoon(p, gun.key);" in guards and "giveWeaponTo(" not in guards
_spawn = (ROOT / "src" / "spawn.cpp").read_text(encoding="utf-8")
_async = _spawn[_spawn.index("// ---- The same requests without waiting"):]
assert "scriptWait(0)" not in _async and _async.count("kUnpinRva") == 1 and "== 5) {" in _async, "released only once the task is done"
for name in ("giveWeaponStart", "spawnPedStart", "asyncState"):
    assert f" {name}(" in _async and name in (ROOT / "sdk/inc/main.h").read_text(encoding="utf-8")
for row in ('action("Fill body armour now"', 'toggle("Infinite body armour"', 'action("Lightning strike (where I look)"', 'choice("Auto-drive style"'):
    assert "described(" + row in menu, row
_slow = menu[menu.index("void tickLabsSlow() {"):]
assert _slow.index("armourKeep(me())") < _slow.index("if (!g_labsEnabled) return;"), "armour works without Labs"
assert "    tickBodyShape();\n" in menu and "g_driveMode == 2 && !g_labsEnabled" in menu
print("round 33 checks PASS")

# ---- round 34 (2026-12-17): mini bar while driving, numpad with NumLock off --------------------------------------------
for k, v in (("VK_CLEAR", "K_SELECT"), ("VK_HOME", "K_TAB_PREV"), ("VK_INSERT", "K_BACK"), ("VK_DELETE", "K_ALT")):
    assert f"case {k}: return {v};" in menu
assert "right || pageUp ? 1 : left ? -1 : 0" in mini and "VK_CLEAR, VK_HOME, VK_END, VK_INSERT" in mini
assert '"\\nbarplay="' in menu and '"miniplay=1"' not in menu, "the old default OFF is not read back"
_core = (ROOT / "src" / "core.cpp").read_text(encoding="utf-8")
assert "vk == VK_INSERT && (consoleOpen() || !keyKeptFromGame(vk))) { requestReload();" in _core
print("round 34 checks PASS")

# ---- round 35 (2026-12-17): garage experiment reads without the region query, bounded wait, control row ----------------
_gi = menu[menu.index("std::vector<vhgarage::InvItem> items(uint64_t inventory) {"):]
_gi = _gi[_gi.index("for (uint64_t g = 0;"):_gi.index("\n}\n")]
assert "readGame(" not in _gi and "copyGameMemory(" not in _gi, "no VirtualQuery per item: that was 2.4 s a scan"
assert "g_copy.tries += scanMs > 50 ? 10 : 1;" in menu and "g_copy.tries < 20" in menu
assert 'risky(described(action("Garage: copy the car into a free spot"' in menu
print("round 35 checks PASS")

# ---- round 37 (2026-12-17): the user chooses car and garage; only a spare copy can be removed ----------------------------
assert 'described(choice("Garage: car", &g_garageCarIndex, {"Automatic"})' in menu and 'described(choice("Garage: garage", &g_garageIndex' in menu
assert "item.value == &g_garageCarIndex || item.value == &g_garageIndex) return false;" in menu, "never restored into another save"
_rc = menu[menu.index("void garageRemoveChosen() {"):]
_rc = _rc[:_rc.index("\n}\n")]
assert _rc.index("ready(") < _rc.index("planRemoveCopy(") < _rc.index("backUpSaves(") < _rc.index("sehRemoveItem(")
assert "const bool show = g_open && rdShowsRowsOf(currentPage(), DRIVING_P);" in menu  # menu redesign: VEHICLE > Garage
print("round 37 checks PASS")

# ---- rounds 38-40 (2026-12-17): one switch for 10 spots in every garage -------------------------------------------------
assert 'risky(lab(toggle("All garages: 10 spots", &g_garageTen' in menu
for _gone in ('action("Garage slots: read limits', 'into an extra spot", []', 'to 3 spots", []', 'beyond the limit", []', 'counts the new spots", &'):
    assert _gone not in menu, _gone
_mt = menu[menu.index("bool makeTen(bool quiet) {"):]
_mt = _mt[:_mt.index("\n}\n")]
assert _mt.index("localInventory(") < _mt.index("offeredSpots(ten) != 10") < _mt.index("backUpSaves(") < _mt.index("now == own") < _mt.index("writeGameBytes(g.ptr + kItemDef, &ten, 8)") < _mt.index("check == ten"), "checks, backup, write, read back"
assert "!g.real || g.spots >= 10" in _mt, "the parking of a safehouse is left alone"
_ul = menu[menu.index("void useLots(LotsPatch& p, bool longer) {"):]
_ul = _ul[:_ul.index("\n}\n")]
assert "now != (longer ? p.oldList : p.newList)" in _ul, "only over a list that is known"
assert _ul.index("&p.newList, 8") < _ul.index("&p.newCounts, 4") and _ul.index("&p.oldCounts, 4") < _ul.rindex("&p.oldList, 8"), "the count never exceeds the list"
_tl = menu[menu.index("void tickTen() {"):]
_tl = _tl[:_tl.index("\n}\n")]
_tl = _tl[_tl.index("if (g_lotsHeldBack) return;"):]  # 2026-12-19: a load is noticed first, above this (load crash guard)
assert _tl.index("!g_garageTen") < _tl.index("!g_labsEnabled") < _tl.index("GET_IS_LOADING_SCREEN_ACTIVE()") < _tl.index("makeTen(true)") < _tl.rindex("syncLots();")
assert "++tries < 12" in _tl and "vhgaragegame::tickTen();" in menu and "    loadGarageTenAtStart();\n" in menu
print("round 40 checks PASS")

# Round 41 checks (2026-12-18): Kerosene ports, teleport dry ground, map fog, nitro guard, auto-drive, DLL rescan.
ports = (ROOT / "menu" / "kerosene_ports.inc").read_text(encoding="utf-8")
assert '#include "kerosene_ports.inc"' in menu
assert "third_party/LICENSE-Kerosene.txt" in ports and "kerosene_items_catalog.inc" in ports
assert "int sehAddItemTo(" in ports and "int sehAddItemAt(" in ports and "for (const AddSig& s : kAddSigs)" in ports, "add request only after its bytes are checked"
assert "if (!patchContextOk())" in ports and "memcmp(g_base + kPatchRva, kPatchOld, 3) != 0" in ports, "weather patch only on the expected bytes"
assert "for (const Ref& r : kRefs)" in ports, "every weather address is checked first"
assert "const bool ours = g_weatherOwned || S.holdWeather;" in ports, "the fix leaves the menu's own weather alone"
assert 'lab(toggle("Fix game weather"' in menu
assert "nearest dry ground" in menu and "g_tp.afloat = !ENTITY::IS_ENTITY_A_PED" in menu, "dry ground search, not for a vehicle that started afloat"
assert "0x1B95E258670B3C14ull, FALSE" in menu, "map fog comes back when the switch is off"
assert "bool boostCrashModel(const Vehicle& v)" in menu and menu.count("boostCrashModel(v)") >= 3
assert "driveRoadNear(" in menu and "g_driveRetries > 5" in menu
core = (ROOT / "src" / "core.cpp").read_text(encoding="utf-8")
assert "scanning again for up to 30 s" in core
print("ui_contract_test round 41 checks: PASS")

# Second key to open and close the menu (2026-12-18, issue #2): F4 always works; the second key is a Menu Keys row,
# saved in ViceMenu_Keys.ini, not queued as a Lua hotkey and held back from the game while it closes the menu.
_up = (ROOT / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
assert '{K_OPEN, "Open / close menu", "F4", \'B\'},' in _up, "open key is a Menu Keys row, B as second key by default (2026-12-19)"
assert 'if (vk == VK_F4) return "F4 opens the menu";' in _up, "F4 itself can never become a second key"
assert "const bool openKey = vk == VK_F4 || (g_secondKey[K_OPEN] && static_cast<int>(vk) == g_secondKey[K_OPEN]);" in menu
assert "if (!isUpNow && !g_open && !openKey) luaQueueKey(vk);" in menu
assert "return g_secondKey[K_OPEN] && keyDownRaw(g_secondKey[K_OPEN]);" in menu
assert "case VK_F4: return K_OPEN;" in menu, "F4 stays the primary open key"
print("open key checks PASS")

# Built-in Lua mods, ViceHook 0.12-0.16 Lua API subset, fast regeneration, police siren (2026-12-18).
_lh = (ROOT / "menu" / "luahost.cpp").read_text(encoding="utf-8")
_lhh = (ROOT / "menu" / "luahost.h").read_text(encoding="utf-8")
for fn in ('"after"', '"every"', '"cancel"', '"cancel_all"', '"wait"', '"on"', '"off"', '"emit"', '"joaat"',
           '"give_weapon"', '"marker_add"', '"marker_add_for"', '"marker_move"', '"marker_remove"', '"marker_name"', '"has"'):
    assert "{" + fn + ", vh" in _lh, fn
assert 'lua_setfield(L, -2, "json");' in _lh and 'lua_setfield(L, -2, "store");' in _lh
assert "Ethan Aldrich, MIT" in _lh, "the ported Lua API names its licence"
assert 'else if (k == "default") m.offByDefault = v == "off";' in _lh, "a built-in mod can ship switched off"
assert "m.switchedOff = chosen != choices_.end() ? !chosen->second : m.offByDefault;" in _lh, "the player's choice wins"
assert "if (live) dropMarkers(*m);" in _lh and "Host::~Host() { close(false); }" in _lh, "markers go with the mod, never off the script thread"
assert "bool setOn(size_t index, bool on);" in _lhh
assert "uint32_t version() override { return 0x000C00; }" in _upstream_inc
assert 'menuFile(L"ViceMenu_LuaMods.ini")' in _upstream_inc and "g_lua.setOn(i, want);" in _upstream_inc, "switch is live and kept"
assert "tickLuaEvents();\n    vhguide::tick();\n    g_luaShapes.clear(), g_luaArrows.clear();  // a mod draws again every frame; switched off or failed, its shapes go at once\n    g_lua.frame();\n    tickLuaMarkers();" in _upstream_inc
assert "giveWeaponTo(ped, weapon)" in _upstream_inc, "vh.give_weapon is the menu's own give"
for mod in ("partner", "map-markers"):
    man = (ROOT / "mods-builtin" / "scripts" / mod / "manifest.ini").read_text(encoding="utf-8")
    assert "default = off" in man and "min_vicehook = 0.12.0" in man, mod
    assert "c:\\users" not in man.lower() and "@" not in man, "no private paths or mail in a shipped manifest"
partner = (ROOT / "mods-builtin" / "scripts" / "partner" / "main.lua").read_text(encoding="utf-8")
assert not re.search(r"[äöüß]|Partner rufen|Notwehr|Liegeplatz", partner), "the shipped partner mod is in English"
assert "install(DIRECTORY mods-builtin/scripts/ DESTINATION bin/scripts)" in cmake
_export = ROOT / "tools" / "export_public_repo.py"  # maintainer-only: not in the public repository
if _export.is_file():
    assert '"mods-builtin/"' in _export.read_text(encoding="utf-8")
_ports = (ROOT / "menu" / "kerosene_ports.inc").read_text(encoding="utf-8")
assert "if (g_fastRegen) regen::tick();" in _ports and "max / 25" in _ports and "now + 1500" in _ports
assert "SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER" not in _ports.replace("recharge multiplier native", ""), "the native that did nothing stays out"
assert "{0x4FD248B1u, 0xE98F6CA0u, 0xECEABCD5u, 0x8B99F1D5u}" in _ports and "countOn(get, v)" in _ports, "siren parts read back"
assert 'toggle("Fast health regeneration", &g_fastRegen)' in menu and 'action("Police siren on / off"' in menu
print("built-in mods, Lua API, regen, siren checks PASS")

# Crash on loading a save (2026-12-18): the longer garage spot lists (our memory) are never in place while the game
# stands still (pause menu), shows a loading screen or fades out, and come back only 15 s after it runs again.
_gl = menu[menu.index("bool lotsMustRest() {"):]
_gl = _gl[:_gl.index("\nvoid tickTen() {")]
assert "MISC::GET_FRAME_COUNT()" in _gl and "DLC::GET_IS_LOADING_SCREEN_ACTIVE()" in _gl and "CAM::IS_SCREEN_FADED_OUT()" in _gl
assert "g_lotsRestUntil = now + 15000;" in _gl and "useLots(p, false);" in _gl
assert "void tickHeld() {\n    vhgaragegame::guardLotsForLoads();" in menu, "the guard runs first, also without a player"
_tt = menu[menu.index("void tickTen() {"):]
assert _tt.index("if (g_lotsHeldBack) return;") < _tt.index("syncLots();"), "no longer list comes back while held back"
print("load crash guard checks PASS")
_tt2 = menu[menu.index("void tickTen() {"):]
assert _tt2.index("DLC::GET_IS_LOADING_SCREEN_ACTIVE()") < _tt2.index("if (g_lotsHeldBack) return;"), "a load is noticed while the lists are held back"
assert "newPlayer ||" in _tt2 and "stillTicks >= 2" in menu
print("re-apply after load checks PASS")

# 2026-12-19, round 2 of the built-in mods: money, dark screen and keys for Lua; six more built-in mods.
_lh = (ROOT / "menu" / "luahost.cpp").read_text(encoding="utf-8")
for _f in ('{"cash", vhCash}', '{"cash_add", vhCashAdd}', '{"cash_take", vhCashTake}', '{"dim", vhDim}', '{"key_down", vhKeyDown}'):
    assert _f in _lh, _f
assert 'amount < 1 || amount > 5000' in _lh and 'amount < 1 || amount > 20000' in _lh, "Lua money stays in small steps"
assert "walletAddCash(amount)" in _upstream_inc and "walletTakeCash(amount)" in _upstream_inc
_take = menu[menu.index("std::string walletTakeCash(int64_t amount) {"):]
_take = _take[:_take.index("\nstruct IndirectOutcome {")]
assert "gameCodeMatches(base + kRvaInvPayOut, kPayOutHead" in _take and "kRvaInvPayOut + 19, kPayOutTail" in _take, "code bytes checked"
assert "if (before < amount)" in _take and "transaction == none" in _take, "never past the wallet; no transaction, no claim"
assert "kRvaInvPayOut = 0x011FC840" in menu and "kUseUpReason = 0x518E5C1Cu" in menu
_dim = _upstream_inc[_upstream_inc.index("void drawLuaDim() {"):]
assert "now - g_luaDim.lastCall > 30000" in _dim, "a dark screen lifts by itself"
assert _upstream_inc.count("liftLuaDim();") >= 2, "switching a mod off or reloading lifts it"
assert "drawLuaDim();  // a Lua mod's dark screen" in menu
for _m in ("sleep", "pet", "courier", "bounty", "houses", "cruise-control"):
    _dir = ROOT / "mods-builtin" / "scripts" / _m
    _man = (_dir / "manifest.ini").read_text(encoding="utf-8")
    _src = (_dir / "main.lua").read_text(encoding="utf-8")
    assert "default = off" in _man and "author = VINCØ" in _man, _m
    assert "_INITIATE_SCREEN_FADE_OUT" not in _src and "DELETE_ENTITY" not in _src, _m + ": no guessed or pointer natives"
print("built-in mods round 2 checks PASS")

# 2026-12-19: police and service vehicles, uniforms, no key needed, marker look, three more built-in mods.
_svc = (ROOT / "menu" / "service_vehicles.inc").read_text(encoding="utf-8")
assert '#include "service_vehicles.inc"' in menu and '#include "uniforms.inc"' in menu
assert "_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH" in _svc and "0x526BC3A0u" in _svc, "Kerosene's presets and keep-body list"
assert "isTracker(p) || has(mine, p)" in _svc, "the police look never puts a tracker on, nor a part the car has"
assert "deleteVehicle(g_job.v);" in _svc, "the hidden copy is deleted"
assert "g_allowLibrarySpawn" in _svc, "spawning stays behind the experimental switch"
assert "svc::spawnSelected();" in menu and "svc::policeLookOnMyCar();" in menu and "svc::prepareForWorkshop();" in menu
assert "vhuni::wearChosenLook();" in menu and "vhuni::toWardrobe();" in menu and "&vhuni::g_keep" in menu
_uni = (ROOT / "menu" / "uniforms.inc").read_text(encoding="utf-8")
for _sig in ("kModelSig", "kLookSig", "kRecordSig", "kDressSig"):
    assert "gameCodeMatches(g_base + kRva" in _uni and _sig + ", sizeof(" + _sig + ")" in _uni, _sig + " checked before use"
assert _uni.count("__except (EXCEPTION_EXECUTE_HANDLER)") >= 4, "every game routine under SEH"
assert "!vhcompat::known()" in _uni, "build 1.0.2.1 only"
assert "if (x.pin[0]) continue;" in _uni, "only catalogue pieces go into the wardrobe"
assert _uni.count("    {") > 756 and "0x44E21C90u" in _uni
assert "if (what == \"vehicle\") noKeyWatch(e);" in menu and "g_noKeySpawned = true" in menu
_lh = (ROOT / "menu" / "luahost.cpp").read_text(encoding="utf-8")
assert '{"marker_colour", vhMarkerColour}' in _lh and "ownMarker(L, id) &&" in _lh, "only a mod's own markers"
assert "0x40E921D099D2C9B5ull" in _upstream_inc and "0xC2873E904FA62842ull" in _upstream_inc
for _m in ("police-duty", "taxi", "speed-records"):
    _dir = ROOT / "mods-builtin" / "scripts" / _m
    _man = (_dir / "manifest.ini").read_text(encoding="utf-8")
    _src = (_dir / "main.lua").read_text(encoding="utf-8")
    assert "default = off" in _man and "author = VINCØ" in _man and "id = " + _m in _man, _m
    assert "DELETE_ENTITY" not in _src and "repeat" not in _src, _m + ": no pointer natives, no open loops"
print("police, uniforms and built-in mods round 3 checks PASS")

# 2026-12-19: the game's own hint box (menu/hud.inc), in-game guides for Lua mods, training values (menu/training.inc)
_hud = (ROOT / "menu" / "hud.inc").read_text(encoding="utf-8")
for _sig in ("kObjectiveSetSig", "kHintBuilderSig", "kTipSig", "kToastSig"):
    assert _sig + ", sizeof(" + _sig + ")" in _hud, _sig + " checked before use"
assert _hud.count("__except (EXCEPTION_EXECUTE_HANDLER)") >= 3, "every game call under SEH"
assert "!vhcompat::known()" in _hud and "notify(" in _hud, "build 1.0.2.1 only, notification otherwise"
assert "f.unlock)(f.nativeLock)" in _hud, "the UI lock is always released"
assert '{"hint", vhHudHint}' in _lh and '{"guide", vhGuide}' in _lh and 'lua_setfield(L, -2, "hud")' in _lh
assert "vhguide::firstTime(*mm[i]);" in _upstream_inc and "vhguide::tick();" in _upstream_inc
assert "ViceMenu_Guides.ini" in _upstream_inc and '"How Lua mods work"' in _upstream_inc
_builtin = ROOT / "mods-builtin" / "scripts"
_mods = sorted(p.name for p in _builtin.iterdir() if (p / "main.lua").exists())
assert len(_mods) == 19, _mods
for _m in _mods:
    _g = (_builtin / _m / "guide.txt").read_bytes()
    _lines = [l for l in _g.decode("utf-8").splitlines() if l and not l.startswith("#") and not l.startswith("title:")]
    assert 1 <= len(_lines) <= 8 and _g.decode("utf-8").startswith("title: "), _m + ": a guide of 1 to 8 steps with a title"
    for _l in _lines:
        assert len(_l.encode("utf-8")) <= 255 and all(ord(c) >= 0x20 for c in _l), _m + ": step fits the hint box: " + _l
_tr = (ROOT / "menu" / "training.inc").read_text(encoding="utf-8")
assert "replaceBytes(field, &old, &desired, bytes)" in _tr and "!memcmp(before, current, size)" in _tr, "writes compare first"
assert "g_checked.base == a.base && g_checked.size == a.size" in _tr, "VirtualQuery once per arena, not per check"
assert "batch < 16" in _tr and "g_nextCheck = now + 1000" in _tr, "bounded search, a check a second"
assert "!vhcompat::known()" in _tr and "ViceMenu_Training.ini" in _tr
assert '"Set max (level 4)"' in menu and '"Set low (level 1)"' in menu and '"Freeze training (never drops)"' in menu
assert "vhtrain::tick();" in menu and '#include "training.inc"' in menu and '#include "hud.inc"' in menu
print("hud, guides and training checks PASS")

# 2026-12-19: performance log (menu/perf.inc)
_perf = (ROOT / "menu" / "perf.inc").read_text(encoding="utf-8")
assert "vhperf::tickBegin();\n        VH_PERF_CALL(\"handleInput\"" in menu_raw, "the tick is timed from its first part"
assert "vhperf::tickEnd();\n        WAIT(0);" in menu_raw, "and up to the wait, so the gap is the game's own frame"
assert menu_raw.count("VH_PERF_CALL(") >= 45 and "VH_PERF(\"held.every500ms\")" in menu_raw
assert 'VH_PERF_CALL("lua.frame", g_lua.frame());' in _upstream_raw
assert "if (span < 60000" in _perf and "g_nextStallLine = now + 10000" in _perf and "g_nextSlowLine = now + 10000" in _perf, "rate-limited"
assert "gapMs > 5000" in _perf, "pause and loading screens are not counted as frames"
assert "VirtualQuery" not in _perf and "ofstream" not in _perf, "nothing heavy in the timer"
assert '"Performance: the last minute"' in menu
print("performance log checks PASS")

# Police car to keep (2026-12-19): the police car's parts go onto a normal car of the same model, trackers left out
_svc = (ROOT / "menu" / "service_vehicles.inc").read_text(encoding="utf-8")
assert 'action("Police car to keep (the one you sit in)", [] { svc::policeToKeeper(); })' in menu_raw
assert "void policeToKeeper()" in _svc and "void finishKeeper(const Dll& d)" in _svc
assert "if (g_job.kind == 3) return finishKeeper(d);" in _svc
_keep = _svc[_svc.index("void finishKeeper"):_svc.index("void prepareForWorkshop")]
assert "if (isTracker(p)) { ++trackers; continue; }" in _keep, "trackers must stay off the new car"
assert _keep.index("PED::SET_PED_INTO_VEHICLE(me(), normal, -1)") < _keep.index("deleteVehicle(police)"), \
    "the player leaves the police car before it is deleted"
assert "untrack(normal)" in _keep and "moreRegisterVehicle()" in _keep
assert "rememberSpawn" not in _keep, "the kept car must not be in the list of spawns that get deleted"
assert "not the car you sit in" in menu_raw
assert 'action("Make this police car mine (siren and look)", [] { svc::policeToKeeper(); })' in menu_raw
assert "svc::trackerCount(v) > 0" in menu_raw, "My vehicles points police cars to the keeper row"
print("police car to keep checks PASS")

# Stutter fix (2026-12-19): game writes check each memory region once, then copy under SEH
_w = menu_raw[menu_raw.index("bool writeGameBytes(uint64_t address"):]
_w = _w[:_w.index("\n}\n")]
assert _w.index("for (const WritableRegion& r : g_writable)") < _w.index("VirtualQuery("), "known regions skip VirtualQuery"
assert "return sehWriteBytes(address, data, size);" in _w
assert "__except (EXCEPTION_EXECUTE_HANDLER)" in menu_raw[menu_raw.index("bool sehWriteBytes"):menu_raw.index("struct WritableRegion")]
for _name in ("garage.makeTen", "garage.syncLots", "garage.tickTen", "garage.refreshPick", "garage.guardLists"):
    assert '"' + _name + '"' in menu_raw, _name
print("game write stutter checks PASS")

# Built-in mods review (2026-12-19): no home in a guarded tower, buyers get their money back; ground and spam fixes
_houses = (ROOT / "mods-builtin" / "scripts" / "houses" / "main.lua").read_text(encoding="utf-8")
_homes = _houses[_houses.index("local HOMES = {"):_houses.index("local RETIRED")]
assert "pegassi" not in _homes and "z = 185" not in _homes, "the guarded penthouse is not for sale"
assert 'RETIRED = {pegassi = {name = "Pegassi Residences penthouse", price = 19500}}' in _houses
assert "owed = owed + r.price" in _houses and "local function refund()" in _houses, "a retired home is paid back in full"
assert "math.min(5000, owed)" in _houses, "pay-ins stay within vh.cash_add's $5,000"
assert "math.abs(p.z - best.z) <= NEAR_UP" in _houses, "standing at a home means about the same height too"
assert "local function buySpot()" in _houses and "SPOT_PRICE, MAX_SPOTS = 5000, 3" in _houses
assert "Pegassi" not in (ROOT / "mods-builtin" / "scripts" / "houses" / "guide.txt").read_text(encoding="utf-8")
_courier = (ROOT / "mods-builtin" / "scripts" / "courier" / "main.lua").read_text(encoding="utf-8")
assert "PLACE_ENTITY_ON_GROUND_PROPERLY\", job.recipient" in _courier
_pet = (ROOT / "mods-builtin" / "scripts" / "pet" / "main.lua").read_text(encoding="utf-8")
assert "paused until the next start" in _pet, "no note every 15 s when the dog cannot be called"
print("built-in mods review checks PASS")

# vh.find_model (2026-12-19 log: "Pet: dog model not found"): animals are named "Dog (crm_dog_...)" in the model
# dictionary; the name in brackets finds them too. Every model a built-in mod asks for is in the shipped dictionary.
_uf = (ROOT / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
assert 'const size_t open = name.rfind(" (");' in _uf and "name.substr(open + 2, name.size() - open - 3)" in _uf
_names = set()
for _line in (ROOT / "package" / "bin" / "ViceHook_ModelNames.tsv").read_text(encoding="utf-8").splitlines():
    _c = _line.split("\t")
    if len(_c) >= 4 and _c[1] == "spawn_key64" and _c[0] in ("vehicle", "ped", "animal", "object"):
        _names.add(_c[3])
        _m = _re.match(r".* \((.+)\)$", _c[3])
        if _m:
            _names.add(_m.group(1))
for _f in sorted((ROOT / "mods-builtin" / "scripts").glob("*/main.lua")):
    for _s in _re.findall(r'"((?:a|s|crm|csb|ig|u)_[a-z0-9_]+_\d\d)"', _f.read_text(encoding="utf-8")):
        assert _s in _names, f"{_f.parent.name}: model {_s} is not in ViceHook_ModelNames.tsv"
print("lua find_model checks PASS")

# Library spawns of people and animals (2026-12-19 log: the waiting call held the menu 15.6 s): sent without waiting,
# reported by tickPendingLibrarySpawns within 20 s.
_menu = (ROOT / "menu" / "menu.cpp").read_text(encoding="utf-8")
assert "if (const uint32_t ticket = spawnPersonSoon(key, position, heading)) {" in _menu
assert 'VH_PERF_CALL("held.librarySpawns", tickPendingLibrarySpawns());' in _menu
assert "GetTickCount64() - s.since > 20000" in _menu
print("library spawn without waiting checks PASS")

# 2026-12-19: every Lua mod is marked as in testing (card, Lua scripts row, switch, guide); About opens from a tab.
_uf = (ROOT / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
assert 'it.label = m.name + "  (in testing)";' in _uf
assert '", in testing)", [i] {' in _uf and '"IN TESTING (not confirmed in game yet). "' in _uf
assert "All Lua mods are still in testing" in _uf
assert 'RD_OPEN("Versions, build, layer, log path", ABOUT_P)' in (ROOT / "menu" / "redesign_layout.inc").read_text(encoding="utf-8")
assert "All Lua mods are in testing" in (ROOT / "README.md").read_text(encoding="utf-8")
print("lua mods in testing checks PASS")

# VODKA as the test layer (2026-12-19): the phone guard reads VODKA's key file, the weather fix stays and notes the
# layer's own fix, the README carries the VODKA and Linux note, and overlapping rows are kept.
assert 'GetEnvironmentVariableW(L"LARP_MNK_BINDINGS"' in menu_raw and 'keys = vodka ? "Up" : "Up, 1";' in menu_raw
assert 'return VK_NUMPAD0 + (n[len] - \'0\');' in menu_raw and "bool runsOnVodka()" in menu_raw
_kp = (ROOT / "menu" / "kerosene_ports.inc").read_text(encoding="utf-8")
assert "constexpr uint32_t kUpdateDynamicRva = 0x02370F50;" in _kp and 'if (const std::string note = layerNote(); !note.empty()) t += "; " + note;' in _kp
assert "if (memcmp(g_base + kPatchRva, kPatchNew, 3) == 0) { g_patchSeen = true; return; }" in _kp  # never undoes the layer's patch
_readme = (ROOT / "README.md").read_text(encoding="utf-8")
assert "VINCØ is tested and developed on [VODKA](https://github.com/skuza-oss/vodka) since 2026-12-19." in _readme
assert "**Linux:** confirmed through Wine / Proton" in _readme and "stay in the menu, because other layers lack them" in _readme
assert "github.com/larpcity" not in _readme  # no link to the blocked repository
print("vodka layer checks PASS")

# VODKA hides the cursor by an empty shape: the overlay answers WM_SETCURSOR with an arrow while the menu has the mouse.
_ov = (ROOT / "src" / "overlay.cpp").read_text(encoding="utf-8")
assert "if (message == WM_SETCURSOR && g_mouseModeApplied.load(std::memory_order_relaxed) && LOWORD(lParam) == HTCLIENT) {" in _ov
assert _ov.count("SetCursor(menuArrow());") == 3 and "static const HCURSOR arrow = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));" in _ov
print("vodka cursor checks PASS")

# B is the default second key to open and close the menu (2026-12-19, keyboards without F keys).
_uf2 = (ROOT / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
assert "{K_OPEN, \"Open / close menu\", \"F4\", 'B'}," in _uf2 and "Default B, for keyboards without F keys" in _uf2
# typing (text edit, name dialog, searches) is handled before the open key is looked at
_ok = menu_raw.index("void onKey(DWORD vk,")
_body = menu_raw[_ok:menu_raw.index("Key k = keyOf(vk);", _ok)]
assert _body.index("textEditKey(vk, scanCode)") < _body.index("const bool openKey")
assert _body.index("globalSearchKey(vk)") < len(_body) and "if (take(K_OPEN)) setMenuOpen(!g_open);" in menu_raw
assert "**F4** or **B**" in (ROOT / "README.md").read_text(encoding="utf-8")
print("second open key B checks PASS")

# ---- 2026-12-19: rows confirmed in game on VODKA leave Labs ------------------------------------------------------
for row in ('described(toggle("Zero damage (all 19 damage types)"', 'described(toggle("Full damage proofs"',
            'described(choice("NPC melee damage"', 'described(toggle("Freecam"', 'described(toggle("Ghost observer"'):
    assert row in menu, row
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
for log in ('"ViceMenu: zero damage ON:', '"ViceMenu: full damage proofs ON:', '"ViceMenu: NPC melee damage "'):
    assert log in menu, log
assert 'lab(choice("Weapon damage", &g_more.weaponMult' in menu and "which of the two does it is still open" in menu
print("vodka confirmed rows checks PASS")

# ---- 2026-12-19: game state (pause flags), weather widget, density getters, field of view, map click teleport ----
gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
asm = (ROOT / "menu/fov_stub.asm").read_text(encoding="utf-8")
cm = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
assert "enable_language(ASM_MASM)" in cm and "menu/fov_stub.asm" in cm
assert "$<$<COMPILE_LANGUAGE:CXX>:/EHa>" in cm, "C++-only flags must not reach ml64"
assert '#include "game_state.inc"' in menu and "    vhgs::tick();\n    vhgs::drawWidget();\n" in menu
# only build 1.0.2.1, SEH-guarded reads, no VirtualQuery in the widget / screen path
assert "vhcompat::known()" in gs and "__try {" in gs and "VirtualQuery(" not in gs
assert "if (now - g_screenAt < 250) return g_screen;" in gs and "if (now - g_wtAt < 1000) return;" in gs
for rva in ("0x09848C01", "0x0ABBE2E0", "0x0ABBE2E1", "0x07446278", "0x0999ABD8", "0x04DF8430", "0x01C46AD2",
            "0x0AB45E80", "0x0AB45EB8", "0x0AB46190", "0x0AB46194", "0x0AB46198", "0x000E9F40", "0x04F566A0",
            "0x053AFAC5", "0x053D3CD0"):
    assert rva in gs, rva
# the widget hides over game screens and the menu; the temperature is called an estimate in the row text
assert "if (!inGame() || g_open || screen() || g_widgetsHidden) return;" in gs
# 2026-12-19: widget in game / in the menu / both; in the corner; on Home; density through natives where VODKA holds the getter
assert '{"Off", "In game", "In the menu", "Both"}' in menu and 'choice("Widget position", &vhgs::g_widgetPos' in menu
assert "x = right ? 1.f - kWeatherW * s - mx : mx;" in gs and "    y = bottom ? (right ? 1.f - kWeatherH * s - my : 0.58f) : my;" in gs
assert "if (page == MAIN) y += vhgs::drawMenuCard(x, y, w);" in (ROOT / "menu/redesign_view.inc").read_text(encoding="utf-8") and "if (!inMenu()) return 0.f;" in gs
assert "g_densNative[i] = true;" in gs and "if (!vhgs::g_densNative[1]) VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME" in menu
assert "The game has no temperature: it is an estimate" in menu
# code patches only after checking the exact bytes; FOV jump written with one 16-byte compare-exchange
assert "static const uint8_t kStore[5] = {0xC5, 0xFA, 0x11, 0x41, 0x50};" in gs and "_InterlockedCompareExchange128(" in gs
assert "static const uint8_t kHead[4] = {0xC5, 0xFA, 0x10, 0x05};" in gs and "InterlockedExchange(reinterpret_cast<volatile LONG*>(address)" in gs
assert 'extern "C" float vhFovFilter(float fov, void* frame)' in gs and "g_fovRecent" in gs
# the stub keeps flags, volatile integer registers and xmm1-xmm5, then does the game's own store
for part in ("pushfq", "popfq", "and rsp, -16", "movdqu xmmword ptr [rsp+160], xmm5", "call vhFovFilter",
             "vmovss dword ptr [rcx+50h], xmm0", "jmp qword ptr [vhFovReturn]"):
    assert part in asm, part
# new code-changing rows are Lab rows, Labs OFF undoes them
for row in ('lab(choice("Parked cars", &vhgs::g_densPick[1]', 'lab(choice("Scenario people", &vhgs::g_densPick[0]',
            'described(choice("Field of view (game camera)", &vhgs::g_fovPick'):
    assert row in menu, row
assert "vhgs::labsOff();" in menu and "densityUnpatch(i);" in gs
assert 'described(choice("Weather widget", &vhgs::g_widget' in menu and 'described(toggle("Teleport on map click", &vhgs::g_mapClickTp' in menu
assert "if (!running || screen() || g_open) return;" in gs, "map click teleport waits until the map is closed"
# credits for the method and the facts
assert "VI-FirstPerson" in gs and "(erfet, MIT)" in gs and "gta6-fov-wheel (MIT)" in gs and "GPL-3.0: facts only" in gs
# pause menu: the tick does not starve when the elected script ends while the frame counter stands
core = (ROOT / "src/core.cpp").read_text(encoding="utf-8")
assert "takes over" in core and "if (thread <= 0 || now - g_lastTickMs < 1000) return;" in core
assert "if (g_lastTickMs && GetTickCount64() - g_lastTickMs > 1000) tickFromScript();" in core
print("game state checks PASS")

# 2026-12-19: Spawn and get in (vehicles that are hard to enter on foot); Lua spawns never seat anyone
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
_up = (ROOT / "menu/upstream_features.inc").read_text(encoding="utf-8")
assert "void seatIfAsked(const Vehicle& v, const char* what)" in _m and "PED::SET_PED_INTO_VEHICLE(me(), v, -1);" in _m
assert "g_seatInSpawn = false;  // the spawn failed or was refused" in _m
assert "else if (it->arg == 3) spawnAndGetIn([&] { spawnLibraryRecord(page, recordIndex); });" in _m
assert 'described(action("Spawn selected vehicle and get in"' in _m and "seatIfAsked(created, m.name.c_str());" in _m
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
assert 'described(choice("Crowd (riot and war)", &g_riotCrowd' in _m and "if ((g_riot || (g_war && g_labsEnabled)) && g_riotCrowd > 0) {" in _m
assert "(g_war ? 2.f : 1.f) * kRiotCrowd[std::clamp(g_riotCrowd, 0, 4)] * (S.peds != 4 ? kDensity[S.peds] : 1.f)" in _m
assert 'RD_ROW(PEOPLE_P, "Crowd (riot and war)", "Crowd (riot and war)", "")' in (ROOT / "menu/redesign_layout.inc").read_text(encoding="utf-8")
print("riot crowd checks PASS")

# 2026-12-19: shelling in salvos where the fighting is, logged; bigger war; never near you or your car
_r = (ROOT / "menu/riot.inc").read_text(encoding="utf-8")
assert "const WarShells kWarShells[] = {{0, 0, 0, 0}, {10000, 18000, 1, 2}" in _r and "kWarShells[std::clamp(g_warShells, 0, 4)]" in _r
assert "if (distanceBetween(spot, at) < 20.f) return true;" in _r and "v != g_warLastCar && v != myVehicle()" in _r
assert "shelling: %d salvos, %d impacts, %d cars" in _r and "const int kWarSizes[] = {10, 20, 32, 48, 60};" in _r
assert "kWarSizes[std::clamp(g_warSize, 0, 3)]" not in _r and "constexpr std::size_t kWarMostFighters = 100;" in _r
assert "if (g_fighters.size() >= kWarMostFighters) return;" in _r and "g_troopsLeaving.push_back(t.ped);" in _r and "tickPendingTroop() {\n    tickLeavingTroops();" in _r
print("war chaos checks PASS")

# 2026-12-19: tag 2 is the Molotov in 1.0.2.1 - real explosions use 0 (grenade), 26, 38, 40
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
_r = (ROOT / "menu/riot.inc").read_text(encoding="utf-8")
assert "ADD_EXPLOSION(" in _m and not re.search(r"ADD_EXPLOSION\([^;]*?, 2, ", _m + _r), "no Molotov where an explosion is meant"
assert "FIRE::ADD_EXPLOSION(hit, shellTag(), 1.0f, TRUE, FALSE, 0.8f);" in _r and "kExpTankShell = 40" in _r
print("explosion tag checks PASS")

# 2026-12-19: speedometer gauge and cruise control (no invented rev/gear natives; keys left to the Lua mod while it runs)
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
_m = (ROOT / "menu/menu.cpp").read_text(encoding="utf-8")
assert "void drawSpeedo(bool shown)" in _gs and "VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v)" in _gs and "RPM" not in _gs.upper().replace("REVS", "")
assert "if (g_cruiseKeys && !g_open) {" in _gs and "if (keyDown('S') || keyDown(VK_SPACE)) return cruiseStop(\"BRAKE\");" in _gs
assert "vhgs::drawSpeedo(S.showSpeed);" in _m and 'described(toggle("Cruise control keys", &vhgs::g_cruiseKeys)' in _m
assert "bool speedometerCruise() override { return vhgs::g_cruiseKeys; }" in (ROOT / "menu/upstream_features.inc").read_text(encoding="utf-8")
_lua = (ROOT / "mods-builtin/scripts/cruise-control/main.lua").read_text(encoding="utf-8")
assert "vh.speedometer_cruise()" in _lua and "local function aside()" in _lua
assert "drawCruise(cx, cy + 0.031f, 0.0165f, 0.0095f, tex, true);  // under the speed, inside the dial" in _gs
print("speedometer checks PASS")

# 2026-12-19: the gauge from the anti-aliased atlas, fuel / repair / NOS in it, cruise messages in the widget only
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
_cr = _gs[_gs.index("void cruiseStop("):_gs.index("void readCarGauges(")]
assert "notify(" not in _cr, "cruise control must not use notifications"
assert 'createTexture("VINCO_Speedo.png")' in _gs and "vhspeedo::kFuel" in _gs and "vhspeedo::kRepair" in _gs and "vhspeedo::kPanel" in _gs
assert (ROOT / "assets/brand/VINCO_Speedo.png").exists() and (ROOT / "menu/speedo_atlas.h").exists()
assert "assets/brand/VINCO_Speedo.png" in (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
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

# 2026-12-19: session stats on Home (kept in ViceMenu_Stats.ini, the card says to keep it), day of week, radio key
_ss = (ROOT / "menu/session_stats.inc").read_text(encoding="utf-8")
assert 'menuFile(L"ViceMenu_Stats.ini")' in _ss and "Keep this file when you update" in _ss
assert "d > 350.0" in _ss and "g_lastCash = -1;" in _ss, "teleports and loads must not count"
assert "VirtualQuery(" not in _ss
_rv = (ROOT / "menu/redesign_view.inc").read_text(encoding="utf-8")
assert "if (page == MAIN) y += vhstats::drawHomeCard(x, y, w);" in _rv
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
assert "CLOCK::GET_CLOCK_DAY_OF_WEEK()" in _gs and "if (dow >= 0 && dow < 7)" in _gs
assert "if (!g_radioKey || !g_labsEnabled || g_open) return;" in _gs
assert "if (!g_noScreenEffects || g_visionMode || g_labs.nightVision) return;" in menu
assert 'lab(toggle("Vignette and screen effects off"' in menu
print("session stats checks PASS")

# 2026-12-19: trip computer, navigation widget, sun shower, arrange widgets
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
assert "const bool down = keyDown(VK_NUMPAD3);" in _gs and "now - g_trip.downAt > 1000" in _gs, "NUM 3 steps, held resets"
assert "} else if (hint && g_tripOn) {" in _gs, "the trip value only when the cruise control has nothing to say"
assert "g_nav.on && !g_nav.haveRoute && now - g_nav.setAt < 8000 ? 150 : 300" in _gs and "ENTITY::GET_ENTITY_HEADING(v) : CAM::GET_GAMEPLAY_CAM_ROT(2).z" in _gs, "route reads stay rare; the arrow from the car's nose"
assert "waypoint && readWaypointPlace(&g_nav.dest)" in _gs and "HUD::IS_WAYPOINT_ACTIVE() != FALSE" in _gs
# 2026-12-20: the banner hides on arrival and stays hidden until a new waypoint (or one set again after removal)
assert "if (g_nav.straight < kNavArrive) {" in _gs and "flat(g_navArrivedAt, g_nav.dest) <= 5.f" in _gs
assert "if (!waypoint) g_navArrived = false;" in _gs
assert "Minimap layout (test)" not in menu and "kRadarConfigTypeNative" not in menu
assert "void rimText(" in _gs and "const float glass = 0.62f + 0.28f * light;" in _gs, "navigation: glass denser by day, rimmed text"
assert "VirtualQuery(" not in _gs.split("// ---- Navigation banner")[1].split("// The same card in the menu")[0]
assert 'has(n, "shower_clear")' in _gs and "return SUNSHOWER;" in _gs and "shown = SUNSHOWER;" in _gs
assert 'menuFile(L"ViceMenu_Widgets.ini")' in _gs and "void moveWidget(int i, float x, float y)" in _gs
_sa = (ROOT / "menu/speedo_atlas.h").read_text(encoding="utf-8")
assert "constexpr int kHead = " in _sa and "kHeadAt[72][2]" in _sa and "kIconAt[9][2]" in _sa and "constexpr int kCap[4]" in _sa
assert "if (g_arrange) return vhgs::drawArrange(g_arrangeHot, g_arrangeHeld);" in menu
assert "if (g_arrange) return handleArrangeInput();" in menu and "arrangeEnd(false)" in menu
assert 'action("Arrange widgets on the screen", [] { arrangeStart(); })' in menu
print("trip, navigation and arrange checks PASS")

# 2026-12-20: units like the game, also for the Lua mods
assert "MISC::SHOULD_USE_METRIC_MEASUREMENTS()" in _gs and "if (g_tempF) snprintf(temp" in _gs
assert '{"units", vhUnits}' in (ROOT / "menu/luahost.cpp").read_text(encoding="utf-8")
for _m in ("cruise-control", "speed-records", "courier", "taxi", "houses"):
    _src = (ROOT / "mods-builtin/scripts" / _m / "main.lua").read_text(encoding="utf-8")
    assert "km/h" not in _src and 'vh.units() == "imperial"' in _src, _m
print("units checks PASS")

# 2026-12-20: the waypoint's own route from the game's GPS slots (fixed read path, few points, twice a second)
assert "constexpr uint64_t kRvaGpsSlots = 0x07BC7E88;" in _gs and "kGpsSlotSize = 0x2FB90" in _gs and "kGpsReadPoints = kRoutePts" in _gs and "constexpr int kRoutePts = 256;" in _gs
assert "read = readGpsRoute()" in _gs and "read && g_nav.length >= g_nav.straight * 0.8f" in _gs, "a GPS length only when plausible"
assert "void trackRoute(const Vector3& p)" in _gs and "1.f - std::exp(-dt * 9.f)" in _gs, "the arrow every frame, eased by time"
assert "g_nav.slowAt = now + 150;" in _gs, "a new waypoint is read at once"
assert "kNavW = 0.235f, kNavH = 0.066f" in _gs and "y = 0.1f;" in _gs, "smaller, under the game's compass (2026-12-20)"
assert "VirtualQuery(" not in _gs
print("gps route checks PASS")

# 2026-12-20: widget sizes (menu rows and + / - while arranging), drawn through the scaling helpers
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
for _f in ("void drawWeatherBody() {", "void drawSpeedo(bool shown) {", "void drawNav(bool, bool preview) {"):
    _b = _gs[_gs.index(_f):]; _b = _b[:_b.index("\n}\n")]
    assert "vhtheme::" not in _b and "drawImageRegion(" not in _b and "WidgetScale scaled(" in _b, _f
assert 'snprintf(b, sizeof(b), "%s_size=%d\\n", keys[i], 60 + 10 * g_sizePick[i]);' in _gs
for _r in ("Weather widget size", "Speedometer size", "Navigation widget size"):
    assert f'choice("{_r}", &vhgs::g_sizePick[' in menu, _r
assert "vhgs::resizeWidget(target, 1)" in menu
print("widget size checks PASS")

# 2026-12-20: no VirtualQuery-based reads in the navigation poll or the weather list (they held the game 50 ms / 864 ms)
_navread = _gs[_gs.index("// ---- The game's GPS route"):_gs.index("void trackRoute(")]
assert "copyGameMemory(" not in _navread.replace("copyGameMemory's", "") and "vhgaragegame::sehCopyBytes" in _navread
_wl = menu[menu.index("std::string readGameWeatherList() {"):menu.index("// ---- Story status")]
assert "readGame(" not in _wl.replace("readGame(base +", "") and "vhgaragegame::sehCopyBytes" in _wl
assert 'VH_PERF_CALL("gs.nav", tickNav())' in _gs
print("stutter fix checks PASS")

# 2026-12-20: ideas from other projects (VISE 0.9.1, Kerosene 0.14, ViceHook 0.26; all MIT)
_up = (ROOT / "menu" / "upstream_features.inc").read_text(encoding="utf-8")
_run = (ROOT / "menu" / "run.inc").read_text(encoding="utf-8")
assert "0xF5B05E48C919637Eull" in _up and "void tickSaveWarning()" in _up and 'VH_PERF_CALL("up.tickSaveWarning", tickSaveWarning());' in _up
assert "if (gameIsSaving()) return notify(" in _up and "PostMessageW(best.first, WM_CLOSE, 0, 0);" in _up
assert 'confirmed(described(action("Quit game", [] { quitGame(); })' in menu
assert "constexpr int kUseDefaultGait = 535;" in _run and "gaitRelease();" in _run, "run indoors: the game's default gait"
assert "constexpr int kDriveGpsFlag = 0x4000000;" in menu and "flags = style | kDriveGpsFlag" in menu and "g_driveGpsOff = true;" in menu
assert "constexpr int kWidgets = 4;" in _gs and '"Story meters"' in _gs and "0x90E741FD01D39097ull" in _gs and "0xDBC5FD94E329B1B7ull" in _gs
assert 'choice("Story meters widget", &vhgs::g_meters' in menu and "vhgs::drawMeters(false);" in menu
assert "bool weightUsable()" in _gs and "std::fabs(m[0] * m[4] - 1.f) >= 0.01f" in _gs and 'VH_PERF_CALL("gs.weight", tickWeight());' in _gs
assert "Sun and showers" in _gs and "MISC::GET_RAIN_LEVEL()" in _gs
print("upstream ideas checks PASS")

# 2026-12-20: route arrows - a built-in Lua mod on three new host calls (route, world to screen, shapes)
_lh = (ROOT / "menu" / "luahost.cpp").read_text(encoding="utf-8")
assert '{"gps_route", vhGpsRoute}' in _lh and '{"world_to_screen", vhWorldToScreen}' in _lh and '{"draw_arrow", vhDrawArrow}' in _lh
assert "g_luaShapes.clear(), g_luaArrows.clear();" in _up and "if (g_luaShapes.empty() || g_open || vhgs::screen()) return;" in _up and "g_luaShapes.size() < 400" in _up
assert "drawLuaShapes();" in menu and "GET_SCREEN_COORD_FROM_WORLD_COORD(p, reinterpret_cast<Any>(x), reinterpret_cast<Any>(y))" in _gs
assert "alignas(16) float x[4] = {}, y[4] = {};" in _gs and "g_routeWantedAt" in _gs and "std::fabs(z - p.z) < 4.f" in _gs
_ra = ROOT / "mods-builtin" / "scripts" / "route-arrows"
_man = (_ra / "manifest.ini").read_text(encoding="utf-8"); _src = (_ra / "main.lua").read_text(encoding="utf-8")
assert "default = off" in _man and "id = route-arrows" in _man and "author = VINCØ" in _man
assert "vh.gps_route(" in _src and "vh.world_to_screen(" in _src and "shown >= 25" in _src and "repeat" not in _src and "vh.draw_arrow3d(" in _src
print("route arrows checks PASS")

# 2026-12-20: a guide step can be confirmed (NUM .), only with the menu closed, once per press
assert "constexpr int kGuideNextKey = VK_DECIMAL;" in _up and "const bool pressed = down && !g_keyWasDown;" in _up and "!g_open && keyHeld(kGuideNextKey)" in _up
assert '"  -  NUM . next"' in _up
print("guide skip checks PASS")

# 2026-12-20: 3D route arrows - filled polygons in ViceHook.dll, looked up at run time; our projection checked against the game's
_ov = (ROOT / "src" / "overlay.cpp").read_text(encoding="utf-8")
assert "VH_API void drawPolygon(const float* xy, int count, uint32_t rgba)" in _ov and "count > 32" in _ov and "CreatePathGeometry" in _ov
assert 'GetProcAddress(dll, "drawPolygon")' in _up and "calibrate(raw, Vector3{" in _up and "if (z < 0.5f) return false;" in _up
assert "g_luaArrows.size() < 40" in _up and '{"draw_arrow3d", vhDrawArrow3d}' in (ROOT / "menu/luahost.cpp").read_text(encoding="utf-8")
assert "drawPolygon(" not in _up.replace('"drawPolygon"', "").replace("(drawPolygon)", ""), "never linked directly: an older ViceHook.dll must still load the menu"
print("3D route arrows checks PASS")

# 2026-12-20: camera rotations are radians in this build; the arrows fall back to the game's projection when ours disagrees
assert "const float k = g_rotUnits == 1 ? 0.0174533f : 1.f;" in _up and "if (g_useGame) return z > 0.5f && vhgs::worldToScreen(w, sx, sy);" in _up
assert "GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f)" in (ROOT / "menu" / "game_state.inc").read_text(encoding="utf-8")
print("arrow projection fix checks PASS")

# 0.8.1: mod pages with real switches, sections and sliders; arrows taller, steadier (slow calibration, camera lead)
_lh = (ROOT / "menu/luahost.cpp").read_text(encoding="utf-8")
assert '{"section", pageSection}, {"slider", pageSlider},' in _lh and "a slider has at most 201 steps" in _lh
assert "case lh::Item::SECTION:" in _up and "items.push_back(toggle(it.label, it.on.get()," in _up and "g_luaHeld.push_back(it.value);" in _up
assert "index != LUA_P;" in (ROOT / "menu/menu.cpp").read_text(encoding="utf-8"), "mod page rows are never saved by the menu"
assert "g_rx += (rx - g_rx) * 0.02f" in _up and "std::clamp(a.height, 0.3f, 4.f)" in _up and "Cam camNow(int lead = 0, Cam* rawCam = nullptr)" in _up
_ra = (ROOT / "mods-builtin/scripts/route-arrows/main.lua").read_text(encoding="utf-8")
assert "cfg.heightPct = 250" in _ra and 'section("Steadiness (in testing)")' in _ra
print("mod page and arrow steadiness checks PASS")

# 0.8.1: the wiki, the feature specs, the release gate and the CI workflow
assert (ROOT / "specs/features.toml").exists() and (ROOT / "tools/build_wiki.py").exists() and (ROOT / "tools/release_gate.py").exists()
assert (ROOT / ".github/workflows/build.yml").exists() and "release_gate.py" in (ROOT / "tools/make_release.py").read_text(encoding="utf-8")
assert "[vehicle.repair]" in (ROOT / "specs/features.toml").read_text(encoding="utf-8")
print("wiki and release gate checks PASS")

# 0.8.2-0.8.5 (ROADMAP.md P0 stability, P1 UI, features and Lua)
_core = (ROOT / "src/core.cpp").read_text(encoding="utf-8")
_input = (ROOT / "src/input.cpp").read_text(encoding="utf-8")
_up = (ROOT / "menu/upstream_features.inc").read_text(encoding="utf-8")
_view = (ROOT / "menu/redesign_view.inc").read_text(encoding="utf-8")
_lh = (ROOT / "menu/luahost.cpp").read_text(encoding="utf-8")
_gs = (ROOT / "menu/game_state.inc").read_text(encoding="utf-8")
assert "SetUnhandledExceptionFilter" in _core and "ViceHook_crash_" in _core and "getLastCrashReport" in _core, "crash report"
assert "MH_DisableHook(MH_ALL_HOOKS)" in _core and "MH_Uninitialize()" in _core, "hooks come off on unload"
assert _input.count("noteHook(") >= 1 and "XINPUT_GAMEPAD_LEFT_SHOULDER" in _input[:_input.index("sdlNav")], "hook register, pad block"
assert "VirtualQuery" not in _lh, "live reload reads file dates only"
assert (ROOT / "menu/compat.h").exists() and "vhcompat::known()" in menu and "getGameVersion() != vhwallet::kGameBuild" not in menu
assert '#include "used_natives.inc"' in _up and "Show the last crash report" in _up, "native report, crash row"
assert "ViceMenu_Profile_" in menu and "ViceMenu_Import.ini" in menu and "saveSettingsTo(" in menu, "profiles and import"
assert "ViceMenu_Recent.ini" in _view and "g_rdRecent.size() > 8" in _view, "history kept across starts"
assert '#include "feature_specs.inc"' in _view and "rdMaturity(" in _view and "kRdSpecs" in _view, "specs in the context panel, search by id"
assert "g_widgetsHidden" in _gs and _gs.count("g_widgetsHidden") >= 5, "one switch hides every widget"
assert "permissions = " in (ROOT / "mods-builtin/scripts/route-arrows/manifest.ini").read_text(encoding="utf-8")
assert "vhDenied" in _lh and "Host::changed()" in _lh and "g_luaLive" in _up and "Reload this mod" in _up, "Lua manager"
assert "bool g_luaLive = false;" in _up and "bool g_padMenu = false;" in menu, "author and pad switches are off by default"
assert (ROOT / "specs/research.toml").exists() and (ROOT / "specs/runtime.toml").exists()
print("0.8.2-0.8.5 checks PASS")

# 0.9.0 (ROADMAP.md P2): update check opt-in and read-only, rollback, diagnostic centre, beta programme
_up = (ROOT / "menu/upstream_features.inc").read_text(encoding="utf-8")
assert "bool g_atStart = false, g_beta = false;" in _up, "the update check and the beta channel are off by default"
assert _up.count("WinHttpOpen(") == 1 and "api.github.com" in _up and "/repos/BattleOnTheRock/VINCO/releases" in _up
for banned in ("URLDownloadToFile", "WinHttpWriteData", "CreateProcess", "ShellExecuteW(nullptr, L\"open\", url"):
    assert banned not in _up, f"the update check never downloads, uploads or starts anything ({banned})"
assert "WinHttp" not in (ROOT / "src/core.cpp").read_text(encoding="utf-8"), "ViceHook.dll has no network code"
_readme = (ROOT / "README.md").read_text(encoding="utf-8")
assert "One opt-in network access, nothing else." in _readme and "no telemetry" in _readme, "the README names the network access"
assert "snapshotSettings(\"before-import\")" in menu and "void undoSettings()" in menu and "ViceMenu_Backups" in menu
assert "void buildDiagPage()" in _up and "Copy the diagnostic report" in _up and "VirtualQuery" not in _up[_up.index("void buildDiagPage()"):_up.index("void tickUpstream()")]
assert (ROOT / "tools/install-vinco.ps1").exists() and "-Rollback" in (ROOT / "tools/install-vinco.ps1").read_text(encoding="utf-8")
assert "install-vinco.ps1" in (ROOT / "tools/make_release.py").read_text(encoding="utf-8")
assert (ROOT / "docs/BETA.md").exists() and (ROOT / ".github/ISSUE_TEMPLATE/beta_report.yml").exists() and (ROOT / "tools/publish_wiki.py").exists()
assert 'kVersion[] = "' in (ROOT / "menu/compat.h").read_text(encoding="utf-8")
print("0.9.0 checks PASS")

# 2026-12-20: tester tools, saved people, car extras, clean recording mode
_tt = (ROOT / "menu" / "tester_tools.inc").read_text(encoding="utf-8")
assert '#include "tester_tools.inc"' in _upstream_raw and "vhtest::tick()" in _upstream_raw
assert 'menuFile(L"ViceMenu_TestResults.ini")' in _tt and "VINCO-Test-%04u" in _tt and "copyToClipboard(text)" in _tt
assert "WinHttp" not in _tt and "ShellExecute" not in _tt, "the test report never goes to the network"
assert '"<game folder>"' in _tt and '"<user folder>"' in _tt and '"<user>"' in _tt, "paths and the user name are replaced"
assert "(16 << 20)" in _tt and "std::regex" in _tt and "line.find(kRules[k].needle)" in _tt, "one bounded read, cheap filter first"
assert 'm == "Stable" || m == "Known gap"' in _tt, "only rows not confirmed yet"
assert "index != TEST_P" in menu, "the test list's choices are not saved settings"
assert 'RD_OPEN("Test list for testers", TEST_P)' in layout
assert "if (g_cleanMode) return;" in menu and "if (!g_cleanMode) showNotification" in menu
assert "if (item.flag == &g_cleanMode) return false;" in menu, "clean mode never comes back at start"
assert "VEHICLE::SET_VEHICLE_ALARM(v, FALSE);" in menu and "nextAlarm = now + 250;" in menu
assert "GET_PED_IN_VEHICLE_SEAT(v, -1) != me()" in menu and "nextJump = now + 1000;" in menu
assert 'menuFile(L"ViceMenu_People.txt")' in menu and "g_savedPeople.size() >= 200" in menu
assert "aimablePerson(p)" in menu and "p == otherCharacter()" in menu, "never the player or the other character"
assert '"Spawn the last one again"' in menu and "g_lastSpawnGotIn = g_seatInSpawn" in menu
assert '"Update it with the car I\'m in"' in _upstream_raw and '"Spawn it and get in"' in _upstream_raw
print("2026-12-20 tester tools and extras checks PASS")
