// The two raw calls that put a marker on the map and take it away: one place for the menu's own markers (menu.cpp, "Map blips") and
// for those of the Lua mods (lua/game_side.inc). Included by menu.cpp; tests/luagametest.cpp runs them. Script thread only.
constexpr uint64_t kBlipAddForCoords = 0x09692FFDAAB262ACull, kRemoveBlip = 0xB8555AB50D3C3625ull;
int markerCallAdd(uint32_t style, Vector3 at) {  // the game's number for it, 0: none was made
    return nativeExists(kBlipAddForCoords) ? MAP::BLIP_ADD_FOR_COORDS(style, at) : 0;
}
bool markerCallRemove(int id) {  // the native takes the address of the number and sets it to 0: that is the proof
    if (!nativeExists(kRemoveBlip)) return false;
    Out<uint64_t> cell(static_cast<uint32_t>(id));
    HUD::REMOVE_BLIP(cell.cell());
    return vinco::lastCall == VINCO_CALL_DONE && cell.value() == 0;
}
