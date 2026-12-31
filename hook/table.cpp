// The table every plugin gets (sdk/vinco/hook.h): what is true for the whole run, and for each function the one of the hook that does it.
#include <vinco_version.h>

#include "held.h"
#include "inner.h"

namespace vinco {
namespace {

VincoHook filled() {
    VincoHook h = {};
    h.size = sizeof h, h.version = VINCO_VERSION, h.oldest = 1, h.hookVersion = VINCO_RELEASE_NUMBER;
    h.gameBuild = gameBuild(), h.gameBase = gameBase(), h.gameSize = gameSize();
    h.facts = (knownBuild() ? VINCO_KNOWN_BUILD : 0u) | (overlay::underWine() ? VINCO_ON_WINE : 0u);
    h.folder = homeFolder().c_str(), h.logFolder = logFolder().c_str();

    h.addScript = addScript, h.wait = wait;
    h.callNative = callNative, h.hasNative = hasNative;

    h.addKeys = addKeys, h.dropKeys = dropKeys, h.keyDown = input::keyDown;
    h.blockInput = input::blockInput, h.blockInputFor = input::blockInputFor, h.blockKey = input::blockKey;
    h.mouseMode = overlay::mouseMode, h.mousePosition = overlay::mousePosition, h.mouseWheel = overlay::mouseWheel;

    h.fill = overlay::fill, h.text = overlay::text, h.polygon = overlay::polygon, h.polygonBlend = overlay::polygonBlend;
    h.textureFile = overlay::textureFile, h.textureBitmap = overlay::textureBitmap;
    h.textureUpdate = overlay::textureUpdate, h.textureFree = overlay::textureFree;
    h.image = overlay::image;
    h.directBegin = overlay::directBegin, h.directEnd = overlay::directEnd;
    h.textFilter = overlay::textFilter, h.sharp = overlay::sharp;
    h.notify = overlay::notify, h.notifyPlace = overlay::notifyPlace;

    h.freezeClock = clock::freeze;
    h.hidePhase = phases::hide, h.showPhase = phases::show;
    h.mirrorGlass = mirror::glass, h.mirrorView = mirror::view, h.mirrorOff = mirror::off, h.mirrorHold = mirror::hold;
    h.startPed = tasks::startPed, h.startVehicle = tasks::startVehicle, h.startObject = tasks::startObject;
    h.startGive = tasks::startGive, h.taskState = tasks::state;
    h.vehicleParts = parts::list, h.addVehiclePart = parts::add, h.dropVehiclePart = parts::drop;

    h.log = sayText, h.logPath = logPath, h.hookList = hookList, h.lastCrash = lastCrash, h.setDoing = setDoing;
    h.watchNames = watchNames, h.watchCount = watchCount, h.watchStop = watchStop, h.watchState = watchText, h.watchNext = watchNext;
    h.padStick = padStick;
    h.keepPicture = overlay::keepPicture;
    h.holdPictures = onhold::hold, h.holdLights = onhold::light;
    h.answerNative = answerNative;
    h.limitShots = onhold::limitShots;
    h.ownPixels = ownpixels::hold;
    h.padFeel = feel::set;
    h.noteStep = noteStep, h.noteState = noteState, h.steps = stepList;
    h.padButtons = input::padButtons;
    h.directStays = overlay::directStays;
    return h;
}

}  // namespace

const VincoHook* hookTable() {  // filled at the first question; that is after the game was found
    static const VincoHook table = filled();
    return &table;
}

uint32_t hookList(char* out, uint32_t size) { return giveText(detours().list(), out, size); }

}  // namespace vinco
