// What lists that the page renderer wrote (VH_RENDER_LISTS) cost to paint: the whole picture, and only the places of the three widgets that
// stand in every drive. And whether one of
// the three is painted anew between two lists of one picture that was left alone.
//   listcost <folder> [<folder> ...]    each folder holds w.list and, taken some time later, w2.list
#include <chrono>

#include "paint_harness.h"
#include "support/check.h"

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return std::puts("listcost <folder> [<folder> ...]"), 2;
    const auto ms = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    struct Part { const char* name; float x0, y0, x1, y1; };
    const Part parts[] = {{"weather", 0.0120f, 0.0210f, 0.1475f, 0.1290f}, {"speedometer", 0.8670f, 0.7640f, 0.9880f, 0.9790f}, {"navigation", 0.3820f, 0.9020f, 0.6180f, 0.9790f}};
    for (int k = 1; k < argc; ++k) {
        const std::filesystem::path folder = argv[k];
        const std::string name = folder.parent_path().filename().string();
        vtest::Stage s;
        vinco::List list, later;
        if (!vtest::check(name + ": read", s.open() && s.readList(folder / "w.list", list))) continue;
        vtest::Image seen;
        s.paint(list, seen);
        const auto cost = [&](const std::vector<vinco::Area>& areas) {
            std::vector<double> t;
            for (int n = 0; n < 60; ++n) {
                const double from = ms();
                s.painter.paint(&s.layer, 1, areas.data(), areas.size());
                t.push_back(ms() - from);
            }
            std::sort(t.begin(), t.end());
            return t[t.size() / 2];
        };
        std::printf("      %s: %zu items, all %.2f ms", name.c_str(), list.items().size(), cost({}));
        for (const Part& p : parts) {
            const vinco::Area a{static_cast<int>(p.x0 * s.w), static_cast<int>(p.y0 * s.h), static_cast<int>(p.x1 * s.w), static_cast<int>(p.y1 * s.h)};
            size_t items = 0;
            for (const vinco::Item& i : list.items()) {
                float box[4];
                vinco::Area at;
                if (i.kind != vinco::Kind::picture && s.painter.box(list, i, nullptr, box) && vinco::onWindow(box, s.w, s.h, at)) items += at.left >= a.left - 3 && at.top >= a.top - 3 && at.right <= a.right + 3 && at.bottom <= a.bottom + 3;
            }
            std::printf("; %s %zu, %.3f ms", p.name, items, cost({a}));
        }
        std::puts("");
        vtest::Stage t;
        if (std::filesystem::exists(folder / "w2.list") && t.open() && t.readList(folder / "w2.list", later)) {
            t.plan(later);
            vinco::Damage damage;
const vinco::Change change = damage.find(&s.layer, 1, &t.layer, 1, s.w, s.h, s.painter);
            // Elsewhere things blink for good reason (an alarm behind you, stars that are searched for).
            for (const Part& p : parts) {
                bool hit = change == vinco::Change::everything;
                if (change == vinco::Change::areas)
                    for (const vinco::Area& a : damage.areas())
                        hit = hit || (a.left < p.x1 * s.w && a.right > p.x0 * s.w && a.top < p.y1 * s.h && a.bottom > p.y0 * s.h);
                vtest::check(name + ": a while later the " + p.name + " is not painted anew", !hit);
            }
        }
    }
    return vtest::finish("listcost");
}
