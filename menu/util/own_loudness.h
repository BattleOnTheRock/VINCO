// How loud the game is at this moment, as Windows' own mixer sees it. For the release test: a horn cannot be asked whether it sounds.
#pragma once
namespace vinco {
float ownLoudness();  // the loudest sound of this process just now, 0 to 1; -1: Windows does not say. Takes a few ms: not for every frame of a player
}
