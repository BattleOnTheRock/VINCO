// Paints lists into a picture in memory with Direct2D and DirectWrite, on the processor: it never waits for the graphics card,
// which the game keeps busy. Where these two are missing or fail, the plain painter makes the pixels itself (plain_painter.h). No window here, and nothing global: a test can hold two painters.
//
// The rule everything else follows from: for every list and every set of areas the picture is, inside the areas, bit for bit the
// same as after painting everything; outside not one pixel changes. So the coordinate system is never moved, areas are hard clips
// at whole pixels, and what decides how an item looks is settled before a pass.
//
// A painter belongs to the thread that calls open(): that thread makes all other calls, too.
#pragma once
#include <cstdint>
#include <memory>

#include "damage.h"

namespace vinco {

struct PainterOptions {
    void (*say)(const char* utf8) = nullptr;  // one line for the log
    uint64_t (*clock)() = nullptr;            // milliseconds; null: GetTickCount64
    // 0: the first kind that works; 1: only the picture of WIC; 2: only the DIB of a device context; 3: without Direct2D (plain_painter.h)
    int target = 0;
    // Only for comparing with the renderer before 1.0: texts whose size falls on the same quarter pixel use the size that was asked for first,
    // and what 1.0 paints in another way so that areas are exact (large texts, blended rectangles) is painted as then.
    bool sharedTextSizes = false;
    long (*endOfPass)(void* with, long result) = nullptr;  // for tests: may turn the result of a pass into a failure
    void* with = nullptr;
};

class Painter : public Boxes {
public:
    Painter();
    ~Painter() override;
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    bool open(const PainterOptions& options);  // false, with a line in the log: nothing at all can paint here
    bool size(int w, int h);                   // another size: everything has to be painted again. False: not a size
    bool box(const List& list, const Item& item, const Use* use, float out[4]) override;

    // Paints the layers, the first one lowest. No areas: everything; the painter does so by itself when its picture was lost.
    // False: nothing to show, because Direct2D reported a failure (the target is thrown away, call again) or because it is too
    // early for another try, see pause().
    bool paint(const Layer* layers, size_t count, const Area* areas = nullptr, size_t areaCount = 0);
    const std::vector<Area>& painted() const { return painted_; }  // what the last paint() really painted
    uint64_t pause() const;   // milliseconds until paint() tries again
    bool dead() const;        // no kind of target works here: there will be no picture
    int target() const;       // the kind in use: 1 to 3, 0 before the first paint()
    void startAgain();        // throws away the target and everything made with it

    // A picture of the window's size under the lists, for the page renderer; null: fully see-through, as in the game.
    // The pixels have to stay until the next call.
    void ground(const uint32_t* bgra, size_t row);

    // The finished picture, as long as this object lives (no paint() meanwhile). Null when there is none.
    class View {
    public:
        View(View&&) noexcept;
        ~View();
        const uint32_t* pixels() const { return pixels_; }  // BGRA, colours multiplied by their alpha
        size_t row() const { return row_; }                 // pixels from one row to the next, a multiple of 16
    private:
        friend class Painter;
        View() = default;
        const uint32_t* pixels_ = nullptr;
        size_t row_ = 0;
        void* lock_ = nullptr;
    };
    View view();

    static constexpr int kRowStep = 16;  // rows of this many pixels: with others Direct2D copies the whole picture twice in each pass
    static constexpr int kMostSide = 16384;

    float textSize(float px, int align, int family, int weight);  // the size such a text really gets: `px`, but for sharedTextSizes
    struct Counts { size_t layouts = 0, blends = 0, names = 0, pictures = 0; };
    Counts counts() const;  // what is kept
    struct Parts;           // Direct2D's part, in painter.cpp

private:
    bool box4(const Layer& layer, const Item& item, const Use* use, float out[4]);
    const std::vector<Area>& reachOf(const Layer& layer);
    void tidy(const Layer* layers, size_t count);
    std::unique_ptr<Parts> parts_;
    std::vector<Area> painted_;
};

}  // namespace vinco
