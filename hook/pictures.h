// The pictures that plugins draw: numbers, files, pictures filled from memory, and the copies in the very sizes that are needed.
//
// A picture thread reads files and brings pictures to their size, so that nobody who paints or draws waits for either. The painting
// thread says in plan() what its lists want, gets what is ready and is woken when more of it is.
#pragma once
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "draw_list.h"

namespace vinco {

// 32 bit BGRA, colours multiplied by their alpha, rows without gaps from the top.
struct Pixels {
    int w = 0, h = 0;
    size_t room = 0;
    std::unique_ptr<uint32_t[]> at;
    bool fit(int width, int height);  // makes room, false when there is no memory; what was in it is lost
    size_t bytes() const { return size_t(w) * size_t(h) * 4; }
};

// Finished pixels with a number of their own, so that the painter knows them again.
struct Copy {
    std::shared_ptr<const Pixels> pixels;
    uint64_t serial = 0;
};

// How one picture item of a list is painted. Settled before a pass and unchanged in it.
struct Use {
    uint32_t item = 0;                         // its place in the list
    bool known = false;                        // false: its height follows a picture whose size nobody knows yet
    bool exact = false;                        // the copy has the very size: pixel by pixel. Else it is stretched
    float left = 0, top = 0, right = 0, bottom = 0;  // whole pixels, but for `plain` pictures
    int x = 0, y = 0, w = 0, h = 0;            // the part of the copy
    std::shared_ptr<const Copy> copy;          // null: nothing to show yet
};
inline bool sameUse(const Use& a, const Use& b) {
    return a.known == b.known && a.exact == b.exact && a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom && a.x == b.x &&
           a.y == b.y && a.w == b.w && a.h == b.h && (a.copy ? a.copy->serial : 0) == (b.copy ? b.copy->serial : 0);
}

// A list as it stands on the screen, or shall stand there: where it comes from, and what each of its picture items uses.
struct Layer {
    int source = 0;
    const List* list = nullptr;
    std::vector<Use> uses;  // one for each picture item, in the order of the list
};

struct PictureOptions {
    void (*say)(const char* utf8) = nullptr;     // one line for the log; any thread
    void (*wake)(void* with) = nullptr;          // something a list of the last plan wants is ready; any thread, no lock held
    void* with = nullptr;
    uint64_t (*clock)() = nullptr;               // milliseconds; null: GetTickCount64
    size_t keepCopies = size_t{96} << 20;        // finished copies
    size_t keepCopiesWide = size_t{256} << 20;   // the same in windows above 2560 pixels
    size_t keepSources = size_t{256} << 20;      // pixels of files that were not drawn for 30 seconds
    bool ownScaler = false;                      // for tests: not the scaler of Windows
    bool plain = false;                          // only for comparing with the renderer before 1.0: no size of its own, edges not rounded
};

class Pictures {
public:
    explicit Pictures(const PictureOptions& options = {});
    ~Pictures();  // waits for the picture thread. Never let it run while the process ends: keep the object for ever there
    Pictures(const Pictures&) = delete;
    Pictures& operator=(const Pictures&) = delete;

    // ---- any thread
    int fromFile(const std::wstring& path);     // a number from 0 on, never used twice; -1 with a line in the log when there is no such file
    int fromFile(const char* utf8Path, const std::wstring& home);  // a relative path starts at `home`
    int fromMemory();                           // empty until the first fill()
    bool fill(int id, const uint32_t* bgra, int w, int h);  // copies; sides 1..2048
    void giveBack(int id);                      // the memory goes as soon as no shown list holds the picture; the number stays good
    bool drawn(int id);                         // a drawing call asks: false for a wrong number. Takes giveBack() back
    void forgetAll();                           // all plugins have ended: nothing is kept, the numbers stay used up

    // ---- the painting thread
    void plan(Layer* layers, size_t count, int w, int h);  // fills `uses` and says what is missing
    void settle();                              // for tests and the page renderer: returns when nothing is missing any more (then plan again)

    struct Counts { unsigned reads = 0, scales = 0, failed = 0; double readMs = 0, scaleMs = 0; size_t copyBytes = 0, sourceBytes = 0; };
    Counts counts();                            // since the start; the bytes as they are now

private:
    struct Part {
        int x = 0, y = 0, w = 0, h = 0;
        bool whole = true;
        bool is(const Part& o) const { return whole == o.whole && (whole || (x == o.x && y == o.y && w == o.w && h == o.h)); }
    };
    struct Cut { int left = 0, top = 0, right = 0, bottom = 0; };
    // Where an item's picture goes. `seen`: what the window shows of it, `cut`: what a copy has to hold. Both are all of it, but for a large one.
    struct Place { bool known = false, any = false, large = false; int w = 0, h = 0; float left = 0, top = 0, right = 0, bottom = 0; Part part; Cut seen, cut; };
    // A finished copy: `part` in the size w x h, or of a large one only what `cut` says. It begins at x, y in the pixels of `copy`.
    struct Kept {
        Part part;
        int w = 0, h = 0, x = 0, y = 0;
        Cut cut;
        uint32_t version = 0;
        uint64_t round = 0, when = 0;
        std::shared_ptr<const Copy> copy;
        bool all() const { return !cut.left && !cut.top && cut.right == w && cut.bottom == h; }
    };
    enum class State : uint8_t { known, ready, failed, gone };
    struct Picture {
        bool memory = false, unload = false, sized = false, reading = false;
        State state = State::known;
        std::wstring path;
        int w = 0, h = 0;
        uint32_t version = 0;
        uint64_t round = 0, since = 0, when = 0;     // last plan that wanted it, the plan it was new in, time of the last plan
        std::shared_ptr<Pixels> source;
        std::shared_ptr<const Copy> whole;           // the source as a copy
        std::vector<std::shared_ptr<Pixels>> spare;  // memory pictures: buffers to use again
        std::vector<Kept> kept;
        std::vector<Item> shown;                     // memory pictures: the items of the last plan
    };
    struct Want { Item item; uint64_t since = 0; };
    struct Tools;  // Windows' picture part, used by the picture thread only

    void planAll(Layer* layers, size_t count, int w, int h);
    Place placeOf(const Item& item, const Picture& p) const;
    Kept* find(Picture& p, const Place& at);
    Kept* straight(Picture& p, const Part& part);
    void use(Picture& p, const Item& item, Use& out, bool& missing);
    std::shared_ptr<const Copy> wholeOf(Picture& p);
    void drop(Picture& p);
    void trim(int w);
    void add(const Item& item, bool first);
    bool step(std::unique_lock<std::mutex>& hold);  // one piece of work of the picture thread
    void work();
    void say(const char* format, ...) const;
    uint64_t now() const;

    PictureOptions options_;
    mutable std::mutex lock_;
    std::condition_variable more_, idle_;
    std::vector<Picture> pictures_;
    std::vector<Want> wants_;
    size_t next_ = 0;  // first want nobody looked at
    uint64_t round_ = 0, serial_ = 0;
    int w_ = 0, h_ = 0;
    bool busy_ = false, stop_ = false, noThread_ = false;
    Counts counts_;
    std::unique_ptr<Tools> tools_;
    std::thread thread_;
};

}  // namespace vinco
