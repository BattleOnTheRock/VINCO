// Your own radio station: reads the songs of the folder and plays them (2026-12-24, in testing). radio_core.h says what this belongs to.
//
// Windows itself reads the files (Media Foundation), nothing is brought along for it. Two threads of its own: one looks into the folder and
// reads, one feeds the sound card. The game's threads only leave a word here and never wait. Without start() there is no thread, no open file
// and no sound session, and after stop() neither.
#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "../radio_core.h"
#include "../radio_mix.h"

namespace vinco::radio {

struct Wish {                      // what is to be played; may be said anew at any time
    std::filesystem::path folder;
    std::string ownName;           // of the station of the songs that lie in the folder itself
    std::string station;           // its name; unknown: the first one
    std::string song;              // to begin with, as Now::song had it
    double from = 0.0;             // and the second of it, as Now::at had it
    bool shuffle = true;
    float blend = 4.f;             // seconds
    int announce = 0;              // after so many songs, 0 never
    float volume = 0.36f;          // 0 to 1, see earVolume
};
enum class Doing { off, reading, empty, playing, noSound, noDecoder };
struct Now {
    Doing doing = Doing::off;
    std::string station, artist, title, line, song, trouble;
    bool spoken = false;           // an announcement
    bool still = true;             // nothing is to be heard just now
    double at = 0.0, length = 0.0; // seconds
    std::size_t songs = 0;         // of this station
    int leftOut = 0, broken = 0;
    uint32_t number = 0;           // counts what was begun
    uint32_t folders = 0;          // counts how often the folder was read: stations() may be another list
    float bars[4] = {}, peak = 0.f;
};

class Player {
public:
    enum class Output { windows, nobody };  // nobody: the tests, without any sound session
    struct Host {
        void (*log)(const std::string&) = nullptr;
        std::filesystem::path marker;        // which file is being opened: one that ended the game twice is left out
        Output output = Output::windows;
        void (*tap)(const Frame*, std::size_t) = nullptr;  // gets what goes out (tests)
        float pace = 1.f;                    // nobody: how much faster than a clock
        uint64_t seed = 0;                   // 0: another order every time
        unsigned patience = 0;               // ms without aim() until the song waits (the game loads or hangs), 0: for ever
    };
    explicit Player(Host host);
    ~Player();                               // stop(0)
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    void start(const Wish& w);
    bool stop(unsigned most);                // soft, then every file is closed. False: not over after so many ms, it ends by itself
    bool runs() const;
    void wish(const Wish& w);
    void aim(const Mix& m);
    void step(int songs);                    // 1 the next one, -1 the one before
    void readAgain();                        // the folder, also the songs that did not work
    Now now() const;
    void bars(float (&out)[4]) const;        // only those, for a picture that moves
    std::vector<std::string> stations() const;

private:
    struct Inside;
    std::shared_ptr<Inside> in_;
    Host host_;
};

}  // namespace vinco::radio
