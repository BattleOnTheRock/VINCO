// Measures what one frame of the launch screen costs on this side of the drawing layer: the time frame() takes on a
// canvas that only counts, and how many rectangles, shapes, corners and texts it hands over. Not a test: numbers to
// compare before and after a change of the look.   launch_bench [frames, default 20000]
#include "../menu/launch_ui.h"

#include <chrono>
#include <cstdlib>

using namespace vhlaunchui;

static long long g_rects, g_polys, g_corners, g_texts, g_blends;
static void cRect(float, float, float, float, uint32_t) { ++g_rects; }
static void cPoly(const float*, int n, uint32_t) { ++g_polys, g_corners += n; }
static void cText(const char*, float, float, float, uint32_t, int) { ++g_texts; }
static void cImage(int, float, float, float, float, float) {}
#if __has_include("../menu/launch_look.h")
static void cBlend(const float*, int n, uint32_t, uint32_t, float, float, float, float) { ++g_blends, g_corners += n; }
#endif

int main(int argc, char** argv) {
    const int frames = argc > 1 && std::atoi(argv[1]) > 0 ? std::atoi(argv[1]) : 20000;  // "0" or a word: it divided by zero
    Canvas c{cRect, cPoly, cText, cImage, false, nullptr};
#if __has_include("../menu/launch_look.h")
    c.blend = cBlend;
#endif
    static const char* const names[] = {"language", "home", "welcome", "how", "see", "place", "profile", "life", "mods", "tour", "keysask", "keysboard", "keys", "settings", "saves", "summary", "loading"};
    double all = 0;
    long long allDraws = 0;
    int pages = 0;
    for (int page = LANG; page <= COVER; ++page) {
        State s;
        s.version = "1.0";
        for (const auto& m : kModTexts) s.mods.push_back({m.id, m.id, false, ""});
        s.profile = 2, applyProfile(s);
        s.page = page, s.sel = page == PROFILE ? 2 : 0, s.tour = nextTour(s, 0, 1), s.t = 0.7f;
        Input in;
        in.mouse = true, in.mx = 0.5f, in.my = 0.5f;
        g_rects = g_polys = g_corners = g_texts = g_blends = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int f = 0; f < frames; ++f) {
            s.page = page;
            frame(c, s, in);
        }
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / frames;
        const long long draws = (g_rects + g_polys + g_texts + g_blends) / frames;
        std::printf("%-9s %7.2f us a frame, %4lld draws (%lld rectangles, %lld shapes, %lld blends, %lld texts), %5lld corners\n", names[page], us, draws,
                    g_rects / frames, g_polys / frames, g_blends / frames, g_texts / frames, g_corners / frames);
        all += us, allDraws += draws, ++pages;
    }
    std::printf("mean      %7.2f us a frame, %4lld draws\n", all / pages, allDraws / pages);  // it divided the sum of 11 pages by 9
    return 0;
}
