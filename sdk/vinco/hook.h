// VINCO: what a plugin gets from VINCOHook.dll, in plain C. This table is the only border between the two:
// the plugin links nothing of the hook, and the hook asks the plugin only for vincoStart and vincoStop.
//
// Rules. New functions go to the end. A function never changes its meaning: a changed one gets a new field.
// A field exists in the running hook when VINCO_HAS says so. Unless a line says otherwise: call it from a script only,
// texts are UTF-8 and copied before the call returns, a pointer that may be missing says so.
#ifndef VINCO_HOOK_H
#define VINCO_HOOK_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define VINCO_VERSION 1u

enum {  // VincoHook.facts
    VINCO_KNOWN_BUILD = 1,  // the game build all fixed addresses were read from
    VINCO_ON_WINE = 2
};
enum {  // blockInput, blockInputFor
    VINCO_BLOCK_KEYBOARD = 1,
    VINCO_BLOCK_PAD_NAV = 2,      // d-pad, A, B, X, Y, both shoulders
    VINCO_BLOCK_MOUSE = 4,
    VINCO_BLOCK_LEFT_CLICK = 8,   // only the press of the left mouse button
    VINCO_BLOCK_PAD_DPAD_UP = 16  // only the d-pad's up
};
enum {  // answers of callNative
    VINCO_CALL_DONE = 0,
    VINCO_CALL_NOT_HERE = 1,   // not in a script
    VINCO_CALL_UNKNOWN = 2,    // this game has no such native
    VINCO_CALL_CUT_OFF = 3,    // faulted three times in a row before: not called any more
    VINCO_CALL_FAULT = 4,      // the game's code faulted
    VINCO_CALL_BAD_COUNT = 5   // less than 0 or more than 32 cells
};

enum {  // VincoTextLook.side: which point of the line the given place is. Any other number: VINCO_TEXT_STARTS
    VINCO_TEXT_STARTS = 0,   // the upper left corner
    VINCO_TEXT_CENTRED = 1,  // the middle of the upper edge
    VINCO_TEXT_ENDS = 2,     // the upper right corner
    VINCO_TEXT_AROUND = 3    // the middle of the whole line, as for a name on a map: only such a text turns and has an edge or a plate.
};                           // It is always in the usual font, at most 400 bytes long, its place from -4 to 5, and it does not pass the textFilter
enum {  // VincoTextLook.family; a number outside counts as the nearest one
    VINCO_FONT_USUAL = 0,    // Segoe UI
    VINCO_FONT_NARROW = 1,   // Bahnschrift
    VINCO_FONT_NARROWER = 2  // Bahnschrift, semi-condensed
};
enum {  // VincoTextLook.flags, only with VINCO_TEXT_AROUND
    VINCO_TEXT_ITALIC = 1,
    VINCO_TEXT_PLATE = 2     // `edge` colours a plate with round corners behind the text and not a rim along its letters
};

enum {  // what the drawing calls take at most. Beyond it nothing is drawn, and the log does not say so
    VINCO_FEWEST_CORNERS = 3,
    VINCO_MOST_CORNERS = 32,        // of polygon
    VINCO_MOST_BLEND_CORNERS = 64,  // of polygonBlend
    VINCO_LEAST_PLACE = -4,         // x and y of each corner and of a text with VINCO_TEXT_AROUND: parts of the window from here ...
    VINCO_LARGEST_PLACE = 5,        // ... to here. What lies further out comes from a broken projection
    VINCO_MOST_AROUND_BYTES = 400   // of a text with VINCO_TEXT_AROUND
};

typedef struct VincoRef { uint64_t a, b; } VincoRef;  // a ped, vehicle or object; both 0: none

typedef struct VincoArea { float x, y, w, h; } VincoArea;       // a part of the window: its upper left corner and its size
typedef struct VincoPixels { int32_t x, y, w, h; } VincoPixels;  // a part of a picture in the picture's own pixels
typedef struct VincoTextLook {  // how a line of text looks. It may grow at its end; what is not set is 0, and 0 is always the usual
    uint32_t size;    // sizeof(VincoTextLook); without it nothing is drawn. VINCO_TEXT_LOOK sets it
    float height;     // of the letters' line, a part of the window's height
    uint32_t rgba;
    int32_t side;     // VINCO_TEXT_STARTS ...
    int32_t family;   // VINCO_FONT_USUAL ...
    int32_t weight;   // 100 (thin) to 900 (heavy); 0: 600
    float degrees;    // the last three only with VINCO_TEXT_AROUND: turned clockwise by so much,
    uint32_t edge;    // the colour of a rim or plate, alpha 0: none,
    uint32_t flags;   // VINCO_TEXT_ITALIC, VINCO_TEXT_PLATE
} VincoTextLook;
// A plain line in C:  VincoTextLook look = VINCO_TEXT_LOOK(0.03f, 0xFFFFFFFFu);  hook->text("Hello", 0.1f, 0.2f, &look);
#define VINCO_TEXT_LOOK(height, rgba) {(uint32_t)sizeof(VincoTextLook), (height), (rgba), 0, 0, 0, 0.0f, 0, 0}

typedef void (*VincoScriptFn)(void);
typedef void (*VincoKeyFn)(unsigned long key, unsigned short repeats, unsigned char scan, int arrowBlock, int alt,
                           int wasDown, int isUp);
typedef const char* (*VincoTextFn)(const char* utf8);
// Called by whatever thread of the game runs the script, several at once: no natives, no waiting. after 0: the cells may be changed, the
// native gets those. after 1: it has run, the results may be changed.
typedef void (*VincoAnswerFn)(void* with, uint64_t* cells, int count, uint64_t* results, int resultCount, int after);

enum { VINCO_MOST_HELD = 32, VINCO_MOST_LIGHTS = 16, VINCO_LONGEST_HOLD = 1000 };  // holdPictures: pictures; holdLights: lights; both: ms
typedef struct VincoHeld {  // one of the game's pictures; a store that is not loaded draws nothing
    uint64_t store;                         // key of the picture store
    uint32_t picture;                       // hash of the picture's name
    float x, y, width, height, degrees;     // x, y: the middle; parts of the screen
    uint32_t rgba;                          // 0xRRGGBBAA
    int32_t order;                          // 0 to 11: below 3 under the game's displays, from 9 on over all of them
} VincoHeld;
typedef struct VincoHeldCount {  // since the first list that followed none
    uint32_t frames, missed;                // drawn in; went by without a call of any script
} VincoHeldCount;
typedef struct VincoLight {  // a light of the game that shines to all sides, for one frame
    float x, y, z;
    int32_t r, g, b;                        // 0 to 255
    float range, intensity;                 // metres, 0 to 60; 0 to 100000
} VincoLight;
typedef struct VincoShots {  // limitShots, since the hook started
    uint32_t pulls, shots;                  // pulls of the trigger that were watched; shots of the last one
    int32_t stopped, held;                  // 1: just now no shot is let through; the trigger is held on for the player
} VincoShots;
typedef struct VincoOwnPixels {  // ownPixels: where the game draws the test card
    float x, y, width, height;              // x, y: the middle; parts of the screen
    int32_t order;                          // 0 to 11, as in VincoHeld
    int32_t plain;                          // 0: the colours are meant as a screen shows them (sRGB); 1: as plain numbers
} VincoOwnPixels;
typedef struct VincoOwnPixelsCount {  // since the area began
    uint32_t frames, missed;                // drawn in; went by without a call of any script
    uint32_t textures;                      // of ours that the game holds just now
    int32_t state;                          // 0 nothing, 1 shown, 2 going back, 3 it faulted: none any more in this run
    uint64_t copied, held;                  // bytes: written into textures so far; the memory of all textures together
    float all, longest, making;             // ms: writing and drawing, all pictures together; the longest one; the longest making of a texture
} VincoOwnPixelsCount;
typedef struct VincoMirrorHold {  // mirrorHold: how the glass is to hang in every picture
    float lo[3], hi[3];                     // its box in its own frame, metres
    int32_t out, along, up;                 // which of its axes goes through the glass, along its long side and along its short one: 0, 1, 2
    int32_t turned, flip;                   // 1: the other side is the front; 1: turned half round in its own plane
    float lean;                             // the glass goes so far along `out` for a metre along `along`
    float cx, cy, width;                    // the middle of the box around it and its width, parts of the screen
    float top[3];                           // up in the world, for the way it looks
    float lensX, lensY;                     // parts of the screen for a tangent of 1 across and up, as the plugin measured them; 0: not compared
    int32_t measure;                        // 1: the object is not put, only measured: VincoMirrorHeld says how far the script had it beside its place
} VincoMirrorHold;
typedef struct VincoMirrorHeld {  // since the area began
    uint32_t held, left;                    // pictures in which the glass was put; in which it was left where the script had it
    uint32_t why[4];                        // left: no camera, another lens than the plugin's, no place for it, too far from where it stood
    uint32_t faults;
    float aside, down;                      // the last picture: so far beside its place the script had it, in widths of the screen
    float mean, most;                       // all pictures: on average and at most
    float deep, deepMost;                   // and too far away or too near (0.05: it would have looked 5 % smaller or larger)
    float ms, msMost;                       // what it took: all pictures together; the longest one
    float lensX, lensY;                     // the picture's own lens, as in VincoMirrorHold
} VincoMirrorHeld;
enum { VINCO_TRIGGER_FREE = 0, VINCO_TRIGGER_WEIGHT = 1, VINCO_TRIGGER_CLICK = 2 };  // a resistance all the way; one that gives way in the middle
typedef struct VincoPadFeel {  // padFeel
    uint8_t light, red, green, blue;        // light 1: the light bar has this colour
    uint8_t triggers;                       // 1: the two triggers are as below
    uint8_t left, right;                    // VINCO_TRIGGER_...
    uint8_t leftStrength, rightStrength;    // 0 to 255; the pad knows eight steps
} VincoPadFeel;
enum { VINCO_PAD_IDLE = 0, VINCO_PAD_WORKS = 1,
       VINCO_PAD_WAITS = 2,                 // for the end of a vibration
       VINCO_PAD_REFUSED = -1,              // SDL says no: this pad cannot, or not over this connection
       VINCO_PAD_TAKEN = -2,                // the game's layer does it itself
       VINCO_PAD_BLIND = -3 };              // no SDL3 of the layer, or its calls cannot be listened to: nothing is sent
typedef struct VincoPadState {
    int32_t wired, wireless, others;        // DualSense pads by cable, by Bluetooth (or it is not known); pads of any other kind
    int32_t light, triggers;                // VINCO_PAD_...
    int32_t vibrations;                     // that the layer has begun since padFeel was first used
    uint32_t sent;                          // what we have sent to pads
} VincoPadState;

typedef struct VincoHook {
    // ---- facts, the same for the whole run -----------------------------------------------------------------
    uint32_t size;             // bytes of the running hook's table
    uint32_t version;          // VINCO_VERSION the hook was built with
    uint32_t oldest;           // the oldest plugin version it serves
    uint32_t hookVersion;      // 0xMMmmpp
    uint32_t gameBuild;        // time stamp in the game's PE header
    uint32_t facts;            // VINCO_KNOWN_BUILD, VINCO_ON_WINE
    uint8_t* gameBase;
    uint64_t gameSize;
    const wchar_t* folder;     // mods\VINCO: the menu and all data (never the copy that runs); no backslash at the end
    const wchar_t* logFolder;  // logs in it; exists

    // ---- scripts -------------------------------------------------------------------------------------------
    int (*addScript)(VincoScriptFn main);  // any thread. 1: runs from the next tick on
    void (*wait)(uint32_t ms);             // back to the game for at least that long; 0: until the next tick

    // ---- natives -------------------------------------------------------------------------------------------
    int (*callNative)(uint64_t id, const uint64_t* cells, int count, uint64_t result[16], uint32_t* fault);  // fault may be null
    int (*hasNative)(uint64_t id);         // any thread

    // ---- keys, pad, mouse ----------------------------------------------------------------------------------
    void (*addKeys)(VincoKeyFn handler);   // any thread
    void (*dropKeys)(VincoKeyFn handler);  // any thread
    int (*keyDown)(int vk);                // any thread; the real state, never blocked
    void (*blockInput)(uint32_t what);     // for this tick
    void (*blockInputFor)(uint32_t what, uint32_t ms);  // any thread; at most 2000 ms, what 0 ends it
    void (*blockKey)(int vk);              // for this tick
    void (*mouseMode)(int on);             // any thread; shows the pointer and lets it move freely
    int (*mousePosition)(float* x, float* y);  // any thread; parts of the window, may lie outside 0..1; 0: no mouse mode
    int (*mouseWheel)(void);               // any thread; since the last call, 120 a notch, up is positive

    // ---- drawing: 0..1 of the window from the top left, colours 0xRRGGBBAA; from a script or in a direct frame ---
    // Anything that makes no sense draws nothing, without a word in the log: a null pointer, a number that is not finite, a colour with
    // alpha 0, an empty text, one with VINCO_TEXT_AROUND without a height, too few or too many corners, a place too far out (VINCO_MOST_CORNERS ...).
    void (*fill)(const VincoArea* area, uint32_t rgba);  // a filled rectangle; also alpha 1 is painted, and keeps the mouse from the game
    void (*text)(const char* utf8, float x, float y, const VincoTextLook* look);  // one line
    // A filled shape with smooth edges: x and y of each corner in turn, count is the number of corners, 3 to 32, each place from -4 to 5.
    // One corner more, or one of them further out, and the whole shape is left out.
    void (*polygon)(const float* xy, int count, uint32_t rgba);
    // The same with 3 to 64 corners, from one colour at x0, y0 to the other at x1, y1; beyond both ends the end's colour. One alpha may be 0.
    void (*polygonBlend)(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1);
    int (*textureFile)(const char* utf8Path);  // any thread; relative to folder; -1: not there
    int (*textureBitmap)(void);            // any thread; empty until the first textureUpdate
    int (*textureUpdate)(int texture, const uint32_t* bgra, int width, int height);  // any thread; copies; sides 1..2048
    void (*textureFree)(int texture);      // any thread; drawing it again loads a file again
    void (*image)(int texture, const VincoArea* area, const VincoPixels* part, float opacity);  // part may be null: all of the
                                           // picture. h of 0 or less: as high as the proportions of what is shown ask for.
                                           // A part without size, or that begins left of or above the picture: nothing
    void (*directBegin)(void);             // a frame of the plugin's own thread, on top of the scripts' frame
    void (*directEnd)(void);
    void (*textFilter)(VincoTextFn filter);  // texts of the script list pass it, those of a direct frame and with VINCO_TEXT_AROUND do not; null: none
    void (*sharp)(int on);                 // any thread
    void (*notify)(const char* utf8);      // any thread
    void (*notifyPlace)(int place);        // any thread; 0 bottom left, 1 top left, 2 top centre, 3 top right, 4 bottom right

    // ---- things in the game --------------------------------------------------------------------------------
    int (*freezeClock)(int on);            // 0: not possible
    int (*hidePhase)(int phase, int on);   // 0: not possible
    void (*showPhase)(int phase, int on, const uint8_t* onlyWhile);  // onlyWhile may be null
    int (*mirrorGlass)(const VincoRef* glass, const float* corners, uint32_t* counts);
    int (*mirrorView)(const VincoRef* on, const float* view, uint32_t* count);
    void (*mirrorOff)(void);
    uint32_t (*startPed)(uint64_t model, const float* at, float heading);      // a ticket, 0: refused
    uint32_t (*startVehicle)(uint64_t model, const float* at, float heading);
    uint32_t (*startObject)(uint64_t model, const float* at);
    uint32_t (*startGive)(const VincoRef* ped, uint32_t weapon);
    int (*taskState)(uint32_t ticket, VincoRef* out);  // 1 under way, 2 done, 3 failed or unknown; out may be null
    int (*vehicleParts)(const VincoRef* vehicle, uint32_t* out, int most);     // how many it has, -1: cannot tell
    int (*addVehiclePart)(const VincoRef* vehicle, uint32_t part);
    int (*dropVehiclePart)(const VincoRef* vehicle, uint32_t part);

    // ---- log, reports, watching the game's own native calls -------------------------------------------------
    void (*log)(const char* utf8);         // any thread
    uint32_t (*logPath)(const char* base, char* out, uint32_t size);  // any thread; these three return the bytes needed with
    uint32_t (*hookList)(char* out, uint32_t size);                   // the closing 0 and write only when size is enough
    uint32_t (*lastCrash)(char* out, uint32_t size);
    void (*setDoing)(const char* utf8);    // any thread; stands in a crash report
    void (*watchNames)(const char* pattern, char* out, uint32_t size);
    void (*watchCount)(int seconds, char* out, uint32_t size);
    void (*watchStop)(char* out, uint32_t size);
    int (*watchState)(char* out, uint32_t size);  // 0 nothing, 1 names, 2 counting; out may be null
    uint64_t (*watchNext)(uint64_t after, char* out, uint32_t size);  // any thread; number of the line written, 0: none

    // ---- the pad's sticks (new functions go to the end) ------------------------------------------------------
    int (*padStick)(int right, float* x, float* y);  // 1: pushed, -1..1, right and up are positive; 0: in the middle, or no window
                                                     // of the game in front. All pads together; right 0: the left stick

    // ---- waiting in the middle of a tick --------------------------------------------------------------------
    void (*keepPicture)(void);  // what is drawn in this tick is not all of it: the last whole picture stays, at most 3 s in a row

    // ---- the game's own pictures, drawn by the game itself ----------------------------------------------------
    // The list takes the place of the last one and is drawn in each frame of the game from the next one on, also in those where no script has a
    // turn. After `ms` (at most VINCO_LONGEST_HOLD) it ends by itself: give it again in time. count 0 ends it at once. 0: not possible.
    int (*holdPictures)(const VincoHeld* pictures, int count, int ms, VincoHeldCount* out);  // out may be null

    // ---- lights of the game, in the same way ------------------------------------------------------------------
    // As holdPictures, with a list, a time and a count of its own. A light with a number outside of its bounds refuses the whole list.
    int (*holdLights)(const VincoLight* lights, int count, int ms, VincoHeldCount* out);  // out may be null

    // ---- answering the game's own native calls ----------------------------------------------------------------
    int (*answerNative)(uint64_t id, VincoAnswerFn answer, void* with);  // 1: every call of the game's scripts of this native passes
                                                     // `answer` from now on; null: no more, and nobody is in it when this returns.
                                                     // Ask for it from your script, never from vincoStart: answers are taken away
                                                     // again when a plugin behind you is refused at the start

    // ---- so many shots a pull ---------------------------------------------------------------------------------
    // The player's gun stops after so many shots until the trigger is let go. Counted in each frame of the game, as with holdPictures. After
    // `ms` (at most VINCO_LONGEST_HOLD) it ends by itself: say it again in time. most 0 ends it at once. ped: the player's, on foot. finish 1:
    // a pad's trigger that is let go early is held on until all shots fell, or none came for 0.4 s; with the mouse it ends there. Only where the hook knows the trigger, the left
    // mouse button and the pad's right trigger; with any other key the game shoots as always. 0: not possible.
    int (*limitShots)(const VincoRef* ped, int most, int finish, int ms, VincoShots* out);  // out may be null

    // ---- an area with points of ours, drawn by the game: a test, nothing to build on --------------------------
    // The hook paints a card of 480 x 270 points with a bar that moves, and the game draws it in each of its frames. It calls functions of the game
    // that nobody has tried before, so the game may close. After `ms` (at most VINCO_LONGEST_HOLD) it ends by itself: say it again in time.
    // how null ends it at once. 1: taken; 2: the area before is still going back, ask again; 0: refused; -1: not on this build, nothing was done.
    int (*ownPixels)(const VincoOwnPixels* how, int ms, VincoOwnPixelsCount* out);  // out may be null

    // ---- the light bar and the triggers of a DualSense --------------------------------------------------------
    // Any thread. After `ms` (at most 3000) without another call, or while the game is not in front, the triggers are free and the light is as
    // it was before. want null or ms 0: at once. A vibration of the game always goes first. 0: not possible, `out` says why. Sends nothing
    // to other pads, and never anything to the game.
    int (*padFeel)(const VincoPadFeel* want, int ms, VincoPadState* out);  // out may be null; it says how the last step went

    // ---- what came before a crash -----------------------------------------------------------------------------
    // The last 30 steps and the situation stand in a crash report. Any thread, no memory and no lock.
    // word: small letters, digits, '-' and ':', at most 63 of them; any other word is not noted. shown: what a reader of the report on this
    // PC sees beside it, cut after 63 bytes; may be null.
    void (*noteStep)(const char* word, const char* shown);
    void (*noteState)(const char* words);        // one line, "on=car mission=no"; it takes the place of the last one. At most 3071 bytes
    uint32_t (*steps)(char* out, uint32_t size);  // the steps with their age, one in a line, the newest last; answers like hookList

    // ---- the pad before any script runs -----------------------------------------------------------------------
    // The buttons that are held now, all pads together, as the bits of XINPUT_GAMEPAD, also those kept from the game. For frames of a thread of
    // your own (directBegin), where no key handler is called yet. Any thread. 0: no pad, or another window is in front.
    int (*padButtons)(uint32_t* buttons);

    // ---- a page that covers the whole window ------------------------------------------------------------------
    // Between directBegin and directEnd: this frame stays over the game's window while another program is in front, behind that program's
    // windows. Everything else goes away then. Said in each frame; for a page over the start or a load, or the game's own screen shows there.
    void (*directStays)(void);

    // ---- a glass that hangs on a vehicle, held in its place on the screen ---------------------------------------
    // Script thread, at every tick. `glass` is an object of yours that hangs on `car`. Once in each picture, when the game knows the camera of
    // that picture, the object is put where `how` says, as seen by that camera; nothing else of it is changed, and where your script put it
    // stays the way back. An object that is not within 2 m of that place is left alone. how null, or a quarter of a second without a call:
    // off. -1: not possible in this run, 0: off or no such object, 1: waiting for a picture, 2: held (or measured). out may be null.
    // Build 1.0.2.1 only.
    int (*mirrorHold)(const VincoRef* glass, const VincoRef* car, const VincoMirrorHold* how, VincoMirrorHeld* out);
} VincoHook;

#define VINCO_HAS(hook, field) \
    ((hook)->size >= offsetof(VincoHook, field) + sizeof((hook)->field) && (hook)->field != 0)

// What a plugin exports.
typedef int (*VincoStartFn)(const VincoHook* hook);  // "vincoStart": 1 runs, 0 unload me. What it switches in here (mouseMode, notifyPlace ...)
                                                     // counts when it has said 1: other plugins, and the game, may be running already
typedef void (*VincoStopFn)(void);                   // "vincoStop": end your threads, write your files

#ifdef __cplusplus
}
#endif
#endif
