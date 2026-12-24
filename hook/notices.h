// VINCO: the notification cards. Texts, places and movement only: no window, no clock, no painter.
// add() and setPlace() from any thread, everything else on the tick thread.
#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace vinco {

class Notices {
public:
    using TextFilter = const char* (*)(const char*);  // the menu's languages; its answer is good until its next call, null: the text stays

    // Where the cards go. Shares of the window, colours 0xRRGGBBAA.
    struct Canvas {
        // At most 64 corners, xy pairs, with a blend from (x0, y0) to (x1, y1).
        virtual void shape(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) = 0;
        // One line, x is its left end. Must not pass the text filter: that has been done.
        virtual void text(const char* utf8, float x, float y, float size, uint32_t rgba) = 0;

    protected:
        ~Canvas() = default;
    };

    static constexpr int kMost = 5;
    static constexpr int kLineLetters = 78;  // fewer on a window clearly narrower than 16:9, where the widest card does not hold them
    static constexpr size_t kMostBytes = 4096;  // of a text; two lines never need more

    void add(const char* utf8);  // null or empty: nothing
    void setPlace(int place);    // 0 bottom left, 1 top left, 2 top centre, 3 top right, 4 bottom right, limited to that

    // After all scripts of a tick. now: milliseconds of a clock that never goes back. width, height: the window in pixels, 0 when unknown.
    // The time of a card starts with the first call that sees it, so nothing runs out unseen while no ticks come.
    // Without memory the cards of this tick are left out.
    void draw(uint64_t now, int width, int height, TextFilter filter, Canvas& canvas);

    // Cuts a text into the lines of a card: `second` is empty when one line of `most` letters is enough. Blanks around a cut go.
    static void breakText(const std::string& text, int most, std::string& first, std::string& second);

private:
    struct Card {
        std::string text, first, second;
        int broken = 0;     // the letters in a line `first` and `second` were made for
        uint64_t born = 0;
        uint64_t life = 0;
        float y = 0;        // upper edge
        bool placed = false;
        bool seen = false;  // drawn after its first moment, when it is still see-through
    };

    void takeIn(uint64_t now, int letters, TextFilter filter);

    std::mutex lock_;                   // of waiting_ only; held for a few instructions
    std::vector<std::string> waiting_;
    std::atomic<int> place_{0};
    // tick thread only
    std::vector<Card> cards_;           // the oldest first
    int shownPlace_ = 0;
    uint64_t last_ = 0;
};

}  // namespace vinco
