// What a plugin made for another loader may ask of us, by name. The recogniser (foreign_files.cpp) compares a file's import table with it, and
// the engine (hook/foreign/) exports exactly these: a name is in here only when there is a function of ours behind it.
// The names, their signatures and their meaning are facts from the public header of ViceHook (docs/COMPATIBILITY.md says which release).
// old names on purpose, whole file: it names the loaders those mods were made for
#pragma once
#include <cstddef>
#include <cstring>

#define VINCO_SERVED_VICEHOOK(X) \
    X(scriptRegister) X(scriptUnregister) X(scriptRegisterAdditionalThread) X(scriptWait) X(unloadHandlerRegister) \
    X(nativeInit) X(nativePush64) X(nativeCall) X(nativeExists) \
    X(keyboardHandlerRegister) X(keyboardHandlerUnregister) X(blockGameInput) X(blockGameKey) X(keyToText) X(getMouseState) \
    X(drawRect) X(drawText) X(drawTextFont) X(getTextWidth) X(drawPoly) X(drawLine) X(drawImage) \
    X(createTexture) X(createTextureFromPixels) X(setTexturePixels) X(releaseTexture) X(preloadTextures) X(showNotification) \
    X(spawnObject) X(spawnVehicle) X(spawnPed) X(giveWeapon) X(getVehicleParts) X(addVehiclePart) X(removeVehiclePart) \
    X(eventSubscribe) X(eventUnsubscribe) X(eventEmit) \
    X(menuPageAdd) X(menuItemAdd) X(menuItemSet) X(menuPageOpen) X(menuRegistryVersion) \
    X(getGameVersion) X(getGameBuildName) X(gameStoryKnown) X(getGameBase) X(getGameImage) X(memRead) X(gameInView) \
    X(getHookVersion) X(getHookFeature) X(getHookBuild) X(getLogPath) X(logLine)

namespace vhforeign {

// Names we know and leave out on purpose: we could not guard the game against what a plugin does with them.
inline bool leftOutOnPurpose(const char* name) {
    static const char* const names[] = {"hookInstall", "hookRemove", "memWrite", "presentRegister", "presentUnregister", "gameImageSet",
                                        "rpfModInstall", "rpfModUninstall", "flowRun", "setFlowRunning", "nativeWatch", "patternFind"};
    for (const char* one : names)
        if (!std::strcmp(one, name)) return true;
    return false;
}
inline bool serves(const char* name) {
#define VINCO_ONE(n) if (!std::strcmp(#n, name)) return true;
    VINCO_SERVED_VICEHOOK(VINCO_ONE)
#undef VINCO_ONE
    return false;
}

}  // namespace vhforeign
