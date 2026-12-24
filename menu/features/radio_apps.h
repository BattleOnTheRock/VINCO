// Your own radio station, the source "What plays on this PC" (2026-12-24, in testing): Spotify, a browser with YouTube, any player. It asks
// Windows what plays (the media sessions behind the media keys of a keyboard) and tells it play, pause, next or back; the program's slider
// in Windows' volume mixer follows the game and is given back exactly. No account, no key, nothing of the network, nothing is recorded:
// the program was started by you, and what it plays never comes in here.
//
// One thread of its own, only between start() and the moment when everything is given back.
#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "../radio_apps_core.h"

namespace vinco::radio {

class Apps {
public:
    struct Host {
        void (*log)(const std::string&) = nullptr;
        std::filesystem::path marker;  // the volumes that were changed, until they are given back
    };
    explicit Apps(Host host) : host_(std::move(host)) {}
    ~Apps() { stop(0); }
    Apps(const Apps&) = delete;
    Apps& operator=(const Apps&) = delete;

    bool owes() const;                      // the last run ended while a program was turned down
    void start(const AppsWish& w);
    void repay();                           // only gives back, waits ten minutes for the program if need be, and ends
    bool stop(unsigned most);               // everything is given back. False: not over after so many ms, it ends by itself
    bool runs() const;
    void wish(const AppsWish& w);
    void press(Press p);
    void toggle();
    AppsNow now() const;

private:
    struct Inside;
    void begin(const AppsWish& w, unsigned patience);
    std::shared_ptr<Inside> in_;
    Host host_;
};
// One look at Windows without changing anything: whether the interface answers, and how many programs and sliders there are.
struct AppsLook { bool answers = false; int apps = 0, sliders = 0; };
AppsLook lookOnce();

std::filesystem::path musicFolder();                  // the one of Windows; empty: there is none
void showFolder(const std::filesystem::path& folder);  // in Explorer

}  // namespace vinco::radio
