// VincoStudio.dll: pictures of the game's own models, made out of the player's own game files. Read-only, no network, writes nothing.
// The menu loads the DLL by its full path when a 3D picture is asked for, and works without it. Any thread may call; nothing here waits for work.
#pragma once
#include <cstdint>

#include "pieces.h"

#ifdef VINCO_STUDIO_EXPORTS
#define VS_API extern "C" __declspec(dllexport)
#else
#define VS_API extern "C"
#endif

// A finished picture: 32-bit BGRA, alpha premultiplied, rows from the top. Called on the module's thread, the pixels are good only during the call. Non-zero = taken.
using VsSink = int (*)(int texture, const uint32_t* bgra, int width, int height);

constexpr int kVsVersion = 3;                    // menu and module come in one package; another number does not fit
constexpr int kVsWidth = 800, kVsHeight = 440;   // fine pictures have twice as much each way

VS_API int vsVersion();
// 1: the game's files are there and fit this module. Looks once, under 5 ms.
VS_API int vsAvailable();
// 1: this model is in the index. "cars/<model name>" or "items/<8 hex digits>". Touches no file.
VS_API int vsHas(const wchar_t* id);
// Asks for a picture and comes back at once. 1: accepted, vsState is 1 until it is there. 0: refused (no sink, texture below 0, a number that is not finite,
// unknown id, no game files, no thread). The newest request wins; a model that is being turned still shows every picture that is finished.
//   yaw        degrees. Vehicle: 0 from behind, 90 nose to the left, 180 nose towards you. Weapon: 0 muzzle to the right, 90 from the butt
//   elevation  degrees, above 0 from above, -85 to 85
//   zoom       0.5 to 3; 1.45 fills the picture and cuts nothing off at any yaw
//   fine       not 0: 1600 x 880
//   paint      RRGGBB, vehicles only
//   pieces     what is fitted now (pieces.h), copied before it comes back. None: as it leaves the shop. A weapon that has pieces need not be in the index.
//              Another set of the same model is another model for everything said here, but what both have in common is not read again.
VS_API int vsTurn(VsSink sink, int texture, const wchar_t* id, float yaw, float elevation, float zoom, int fine, unsigned paint, const VsPiece* pieces = nullptr, int count = 0);
// 0 nothing asked for, 1 a request waits or is worked on, 2 the sink took the picture of the last request, -1 the last request failed (vsWhy).
VS_API int vsState();
// The last finished picture: ms for reading the model (0 when it was in memory) and for drawing. Either may be null.
VS_API void vsCost(float* loadMs, float* viewMs);
// English, one line: why vsAvailable is 0 or vsState is -1, or that a part on the picture is left out because what it sits on is missing. Empty when there is nothing to say. The text stays good for the next fifteen different ones.
VS_API const char* vsWhy();
// Call it every tick until it says 1: then nothing of the module runs any more, its memory is free and the DLL can be unloaded. A vsTurn in between takes it back.
VS_API int vsRelease();
