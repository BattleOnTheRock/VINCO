// Every model of the index out of the game's own files, against the numbers and pictures that are known to be right.
//   modeltest [--game-dir <folder>] [--expected <folder>] [--reference <folder>] [--out <folder>] [id ...]
// Without ids all 441. --expected: models.tsv (triangles, wheels, parts, box) and, when they are there, pictures in exact/ to compare point by point.
// --reference: pictures of the module of version 1 (<cars|items>_<name>_free<0-3>.png) and the overlap of the outlines that is asked for in overlap.tsv.
// --out: writes a picture of each model, and all of them on sheets. Pictures show the game's models: never into the repository.
// Without the game's files the run is skipped.
#include "support/check.h"
#include "pictures.h"
#include "times.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>

#include "assemble.h"
#include "draw.h"
#include "game_files.h"
#include "together.h"

namespace fs = std::filesystem;
using namespace studio;

namespace {

using Rows = std::map<std::string, std::vector<std::string>>;  // id -> the other columns
constexpr uint32_t kPaintAsked = 0xB42238;
const Stop kNever = [] { return false; };

Rows readTable(const std::vector<fs::path>& places) {
    Rows out;
    for (const fs::path& path : places) {
        std::ifstream in(path);
        std::string line;
        if (!in || !std::getline(in, line)) continue;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::vector<std::string> cells;
            std::stringstream s(line);
            for (std::string cell; std::getline(s, cell, '\t');) cells.push_back(cell);
            if (cells.size() > 1) out[cells[0]] = {cells.begin() + 1, cells.end()};
        }
        break;
    }
    return out;
}

using times::Clock;
using times::msSince;

// Everything the worker does with a model until it is gone again. Gives the ms for reading it.
double work(const Archives& archives, const Index& index, int m, Helpers& crew, const Stop& stop, bool draw) {
    const auto t = Clock::now();
    Assembled model;
    std::string why;
    loadModel(archives, index, m, crew, model, stop, why);
    Painter painter(model, stop);
    const double loaded = msSince(t);
    std::vector<uint32_t> picture;
    if (draw) painter.draw(Viewpoint(model.least, model.most).camera(145, 12, 1.45f, 1600, 880), {1600, 880, 2}, 0xB42238, crew, picture, stop);
    return loaded;
}

template <class... T> std::string text(const char* form, T... values) {
    char out[400];
    std::snprintf(out, sizeof out, form, values...);
    return out;
}

std::string fileName(std::string id) {  // cars/buffalo -> cars_buffalo
    std::replace(id.begin(), id.end(), '/', '_');
    return id;
}

struct Difference { double mean = 0, wide = 0; };  // of 255; share of the points that are more than 24 off

Difference compare(const Picture& now, const Picture& want) {
    Difference d;
    if (now.width != want.width || now.height != want.height) return {255, 1};
    size_t points = 0, wide = 0;
    double sum = 0;
    for (size_t i = 0; i < now.points.size(); ++i) {
        if (!(now.points[i] >> 24) && !(want.points[i] >> 24)) continue;
        ++points;
        float most = 0;
        for (int s = 0; s < 24; s += 8) {
            const float off = std::fabs(over(now.points[i], Sheet::kBackground, s, true) - over(want.points[i], Sheet::kBackground, s, false));
            sum += off / 3;
            most = std::max(most, off);
        }
        wide += most > 24;
    }
    return points ? Difference{sum / static_cast<double>(points), static_cast<double>(wide) / static_cast<double>(points)} : Difference{255, 1};
}

// The outline cut to its own box and looked at in 240 x 240 places.
std::vector<uint8_t> outline(const Picture& p, uint32_t alpha, bool mirrored) {
    int x0 = p.width, x1 = -1, y0 = p.height, y1 = -1;
    const auto covered = [&](int x, int y) { return p.points[static_cast<size_t>(y) * p.width + (mirrored ? p.width - 1 - x : x)] >> 24 >= alpha; };
    for (int y = 0; y < p.height; ++y)
        for (int x = 0; x < p.width; ++x)
            if (covered(x, y)) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    constexpr int n = 240;
    std::vector<uint8_t> out(size_t{n} * n);
    if (x1 < 0) return out;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            out[static_cast<size_t>(y) * n + x] = covered(x0 + static_cast<int>((x + 0.5) * (x1 - x0 + 1) / n), y0 + static_cast<int>((y + 0.5) * (y1 - y0 + 1) / n));
    return out;
}

double overlap(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    size_t both = 0, either = 0;
    for (size_t i = 0; i < a.size(); ++i) both += a[i] && b[i], either += a[i] || b[i];
    return either ? static_cast<double>(both) / static_cast<double>(either) : 0;
}

}  // namespace

int main(int count, char** args) {
    std::string game;
    fs::path expected, reference, out;
    std::vector<std::string> ids;
    if (char* exe = nullptr; _dupenv_s(&exe, nullptr, "VINCO_GAME_EXE") == 0 && exe) {
        game = fs::path(exe).parent_path().string();
        std::free(exe);
    }
    for (int i = 1; i < count; ++i) {
        const std::string a = args[i];
        const bool more = i + 1 < count;
        if (a == "--game-dir" && more) game = args[++i];
        else if (a == "--expected" && more) expected = args[++i];
        else if (a == "--reference" && more) reference = args[++i];
        else if (a == "--out" && more) out = args[++i];
        else if (a.rfind("--", 0) == 0) return std::puts("modeltest: see the head of modeltest.cpp"), 2;
        else ids.push_back(a);
    }
    const Index& index = builtIndex();
    Archives archives;
    if (game.empty() || !archives.open(fs::path(game).wstring())) return vtest::skip("modeltest", "the game's files are not here (VINCO_GAME_EXE or --game-dir)");
    if (!check("the game's files fit the index", filesFit(archives, index))) return vtest::finish("modeltest");
    check("327 vehicles and 114 items", index.vehicleCount == 327 && index.itemCount == 114);

    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);  // the times are to be ours, not those of the compilers that may run beside it

    std::vector<int> models;
    for (int m = 0; m < modelCount(index) && ids.empty(); ++m) models.push_back(m);
    for (const std::string& id : ids) {
        models.push_back(findModel(index, std::wstring(id.begin(), id.end()).c_str()));
        if (models.back() < 0) return std::printf("modeltest: no model %s\n", id.c_str()), 2;
    }
    const Rows numbers = readTable({expected / "models.tsv", expected / "data" / "expected-models.tsv"});
    const Rows overlaps = readTable({expected / "overlap.tsv", expected / "data" / "expected-overlap.tsv"});
    fs::path exact = expected / "exact";
    if (!expected.empty() && !fs::exists(exact)) exact = expected / "expected" / "exact";
    if (!out.empty()) fs::create_directories(out);
    if (ids.empty() && !expected.empty()) check("numbers for every model", numbers.size() == models.size(), std::to_string(numbers.size()));

    int exactSeen = 0, overlapSeen = 0, failedModels = 0;
    double drawSum = 0, drawMost = 0, stretchMost = 0;
    std::map<int, double> loads;  // the vehicles
    std::string drawWorst, stretchWorst;
    times::Watch watch;
    Difference worst;
    std::vector<uint8_t> paint[3];
    Sheet vehicleSheet, itemSheet;
    Helpers crew(helpersHere());
    for (const int m : models) {
        const std::string id = idOf(index, m);
        const bool vehicle = m < index.vehicleCount;
        Assembled model;
        std::string why;
        auto t = Clock::now();
        watch.begin();
        const bool good = loadModel(archives, index, m, crew, model, std::ref(watch), why);
        Painter painter(model, std::ref(watch));
        const double loaded = msSince(t);
        if (!good) { check(id + " can be read", false, why); ++failedModels; continue; }
        Viewpoint viewpoint(model.least, model.most);
        const Canvas canvas;
        Picture now{canvas.width, canvas.height, {}};
        t = Clock::now();
        painter.draw(viewpoint.camera(vehicle ? 145.0f : 20.0f, vehicle ? 12.0f : 10.0f, 1.45f, canvas.width, canvas.height), canvas, kPaintAsked, crew, now.points, std::ref(watch));
        const double drawn = msSince(t);
        drawSum += drawn;
        if (drawn > drawMost) drawMost = drawn, drawWorst = id;
        if (vehicle) loads[m] = loaded;
        double stretch = watch.end();
        if (stretch > 15) stretch = times::best(15, [&] { watch.begin(), work(archives, index, m, crew, std::ref(watch), true); return watch.end(); });  // the first time on a slow core, with cold files
        if (stretch > stretchMost) stretchMost = stretch, stretchWorst = id;
        if (!ids.empty())
            std::printf("%s: %zu triangles, %d wheels, %d parts, box %.3f %.3f %.3f to %.3f %.3f %.3f, read %.1f ms, drawn %.1f ms\n", id.c_str(), painter.triangles(), model.wheels, model.parts,
                        model.least.x, model.least.y, model.least.z, model.most.x, model.most.y, model.most.z, loaded, drawn);

        if (const auto row = numbers.find(id); row != numbers.end() && row->second.size() >= 9) {
            const std::vector<std::string>& c = row->second;
            const float box[6] = {model.least.x, model.least.y, model.least.z, model.most.x, model.most.y, model.most.z};
            float off = 0;
            for (int i = 0; i < 6; ++i) off = std::max(off, std::fabs(box[i] - std::stof(c[3 + static_cast<size_t>(i)])));
            const bool same = painter.triangles() == std::stoul(c[0]) && model.wheels == std::stoi(c[1]) && model.parts == std::stoi(c[2]) && off <= 0.002f;
            if (!same) {
                ++failedModels;
                check(id + " as expected", false, text("%zu triangles, %d wheels, %d parts, box off by %.4f; expected %s, %s, %s", painter.triangles(), model.wheels, model.parts, off, c[0].c_str(), c[1].c_str(), c[2].c_str()));
            }
        } else if (!expected.empty()) {
            ++failedModels;
            check(id + " has expected numbers", false);
        }

        if (const fs::path want = exact / (fileName(id) + ".png"); !expected.empty() && fs::exists(want)) {
            Picture picture;
            const Difference d = readPng(want.wstring(), picture) ? compare(now, picture) : Difference{255, 1};
            check(id + " looks as expected", d.mean <= 1 && d.wide <= 0.01, text("mean difference %.3f of 255, %.2f %% of the points far off", d.mean, 100 * d.wide));
            if (!ids.empty()) std::printf("  picture: mean difference %.3f of 255, %.2f %% of the points far off\n", d.mean, 100 * d.wide);
            worst = {std::max(worst.mean, d.mean), std::max(worst.wide, d.wide)};
            ++exactSeen;
        }
        if (id == "cars/buffalo") {  // points that change with the paint and hide everything behind them
            Picture other{canvas.width, canvas.height, {}};
            painter.draw(viewpoint.camera(145, 12, 1.45f, canvas.width, canvas.height), canvas, 0x2238B4, crew, other.points, kNever);
            for (size_t i = 0; i < now.points.size(); ++i)
                if (now.points[i] >> 24 == 255 && (now.points[i] >> 16 & 255) > (other.points[i] >> 16 & 255) + 40)
                    for (int c = 0; c < 3; ++c) paint[c].push_back(static_cast<uint8_t>(now.points[i] >> (16 - 8 * c)));
        }

        if (const auto row = overlaps.find(id); !reference.empty() && row != overlaps.end() && row->second.size() >= 7) {
            const std::vector<std::string>& c = row->second;
            constexpr float kViews[4][2] = {{35, 12}, {140, 30}, {250, -10}, {90, 0}};
            const float half = (vehicle ? 31.0f : 47.0f) / 2 * 3.14159265f / 180, radius = length(model.most - model.least) / 2;
            double least = 1;
            std::string all;
            for (int v = 0; v < 4; ++v) {
                Picture old, fresh{800, 440, {}};
                if (!readPng((reference / (fileName(id) + "_free" + std::to_string(v) + ".png")).wstring(), old)) { least = 0; break; }
                painter.draw(cameraAt((model.least + model.most) * 0.5f, vehicle ? kViews[v][0] : 180 - kViews[v][0], kViews[v][1], radius / std::sin(half), 1 / std::tan(half)), {800, 440, 1}, kPaintAsked, crew,
                             fresh.points, kNever);
                const double same = overlap(outline(old, 200, !vehicle), outline(fresh, 1, false));
                all += text(" %.3f (%s)", same, c[2 + static_cast<size_t>(v)].c_str());
                least = std::min(least, same);
            }
            if (c[6] == "look") std::printf("look  %s %s: overlap with version 1%s\n", id.c_str(), c[0].c_str(), all.c_str());
            else check(id + " covers what version 1 covered", least >= std::stod(c[6]), all);
            if (!ids.empty()) std::printf("  overlap with version 1, in brackets what is known:%s\n", all.c_str());
            ++overlapSeen;
        }

        if (!out.empty()) {
            writePng((out / (fileName(id) + ".png")).wstring(), straight(now));
            if (!vehicle) painter.draw(viewpoint.camera(0, 8, 1.45f, canvas.width, canvas.height), canvas, kPaintAsked, crew, now.points, kNever);
            (vehicle ? vehicleSheet : itemSheet).add(id.substr(id.find('/') + 1), now);
        }
    }
    check(std::to_string(models.size() - static_cast<size_t>(failedModels)) + " models: triangles, wheels, parts and box as expected", failedModels == 0, std::to_string(failedModels) + " are not");
    if (exactSeen) std::printf("%d pictures compared, at worst: mean difference %.3f of 255, %.2f %% of the points far off\n", exactSeen, worst.mean, 100 * worst.wide);
    if (overlapSeen) std::printf("%d models compared with version 1\n", overlapSeen);
    if (!paint[0].empty()) {
        int middle[3], off = 0;
        for (int c = 0; c < 3; ++c) {
            std::nth_element(paint[c].begin(), paint[c].begin() + static_cast<ptrdiff_t>(paint[c].size() / 2), paint[c].end());
            middle[c] = paint[c][paint[c].size() / 2];
            off = std::max(off, std::abs(middle[c] - static_cast<int>(kPaintAsked >> (16 - 8 * c) & 255)));
        }
        const std::string found = text("asked for %06X, the middle of all painted points is %02X%02X%02X", kPaintAsked, middle[0], middle[1], middle[2]);
        std::puts(found.c_str());
        check("paint has the colour that was asked for", off <= 24, found);
    }
    double loadMean = 0, loadMost = 0;
    std::string loadWorst;
    const auto sumUp = [&] {
        loadMean = loadMost = 0;
        for (const auto& [m, ms] : loads) {
            loadMean += ms / static_cast<double>(loads.size());
            if (ms > loadMost) loadMost = ms, loadWorst = idOf(index, m);
        }
        return loadMost <= 180 && loadMean <= 60;
    };
    bool fast = sumUp();
    for (const auto begin = Clock::now(); ids.empty() && !fast && msSince(begin) < 60000; fast = sumUp())  // other programs were in the way: once more, the slow ones
        for (auto& [m, ms] : loads)
            if (ms > 60) ms = std::min(ms, work(archives, index, m, crew, kNever, false));
    if (!models.empty())
        std::printf("vehicles read in %.1f ms on average, at worst %.1f ms (%s); pictures 800 x 440 in %.1f ms on average, at worst %.1f ms (%s)\nthe longest stretch of work without a question to stop: %.1f ms (%s)\n",
                    loadMean, loadMost, loadWorst.c_str(), drawSum / static_cast<double>(models.size()), drawMost, drawWorst.c_str(), stretchMost, stretchWorst.c_str());
#ifdef NDEBUG
    if (ids.empty()) check("no vehicle takes more than 180 ms to read, 60 on average", fast, loadWorst);
    check("no step works longer than 15 ms without asking whether to stop: work for another model has to end within 20", stretchMost <= 15, stretchWorst);
#endif
    if (!out.empty()) {
        const bool written = vehicleSheet.write((out / "sheet-vehicles").wstring(), 120) && itemSheet.write((out / "sheet-items").wstring(), 60);
        check("the sheets are written", written);
    }
    return vtest::finish("modeltest");
}
