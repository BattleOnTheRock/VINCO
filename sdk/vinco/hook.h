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
