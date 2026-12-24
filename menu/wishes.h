// What the player wants of the game: the switches and choices of the first pages, grouped by what they are about. One object for the whole
// menu (g_wish). A setting is saved under the caption of its row, never under a name in here, and a row knows its value by the address:
// the object can neither move nor be copied.
#pragma once

struct PlayerWishes {
    PlayerWishes() = default;
    PlayerWishes(const PlayerWishes&) = delete;
    PlayerWishes& operator=(const PlayerWishes&) = delete;

    struct {
        bool unharmed = false;     // God mode
        bool sureFooted = false;   // No ragdoll
        bool tireless = false;     // Unlimited stamina
        bool swift = false;        // Fast run ...
        int swiftness = 2;         // ... and Run speed, an entry of kRates
        bool leaps = false;        // Super jump
        bool unseen = false;       // Invisible
        bool rooted = false;       // Hold your position
        bool throughWalls = false; // Fly through everything
    } you;
    struct {
        bool noStars = false;      // Never wanted
        int topBefore = -1;        // the highest level the game itself allowed before that; below 1: nothing remembered
        bool sixStars = false;     // Allow six stars
        int starsToGive = 0;       // Number of stars
        bool blindPolice = false;  // Police ignore you
        bool blindPeople = false;  // Everyone ignores you
        bool noPatrols = false;    // No police patrols
    } law;
    struct {
        bool neverEmpty = false;   // Never reload
        bool blastHits = false;    // Exploding shots
        bool deadlyHits = false;   // One shot is enough
    } gun;
    struct {
        bool unbreakable = false;  // Indestructible
        bool mendsItself = false;  // Auto repair
        bool strappedIn = false;   // Always strapped in
        bool unseen = false;       // Invisible vehicle
        int push = 0;              // Engine power, an entry of kPower
    } car;
    struct {
        bool stands = false;       // Stop the clock
        bool likeThePc = false;    // Same time as your PC
        int pace = 0;              // Game speed, an entry of kScales
    } clock;
    struct {
        int sky = 0;               // Weather, an entry of kWeathers
        bool skyStays = false;     // Weather stays like this
        int pull = 0;              // Gravity, an entry of kGravity
    } nature;
    struct {
        int cars = 4;              // Traffic and ...
        int walkers = 4;           // ... Pedestrians, entries of kDensity: the fifth is the game's own
        bool emptyRails = false;   // Rails without trains
        bool emptyWater = false;   // Water without boats
        bool panic = false;        // People run away
    } streets;
    struct {
        bool place = false;        // Coordinates on screen
        bool dial = false;         // Speedometer
    } screen;
};
