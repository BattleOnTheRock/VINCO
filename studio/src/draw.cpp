#include "draw.h"

#include <algorithm>
#include <array>

#include "looks.h"

namespace studio {
namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kNearest = 0.02f;  // metres: a triangle with a corner nearer than this is left out
constexpr int kBandRows = 16;      // picture rows
constexpr int kGrid = 256;         // steps per sample; whole numbers make neighbours meet without a gap
constexpr float kGridLimit = 1 << 27;
constexpr uint32_t kNothing = 0xFFFFFFFF;

// ---------------------------------------------------------------- colour
float toLinear(uint32_t c) {
    const float v = static_cast<float>(c & 255) / 255;
    return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
}

// Linear light to sRGB. The table runs over the square root of the light, where the curve is almost straight.
class Curve {
public:
    Curve() {
        for (int i = 0; i <= kSteps; ++i) {
            const float root = static_cast<float>(i) / kSteps, light = root * root;
            table_[i] = light <= 0.0031308f ? 12.92f * light : 1.055f * std::pow(light, 1 / 2.4f) - 0.055f;
        }
        table_[kSteps + 1] = 1;
    }
    float operator()(float light) const {
        const float place = std::sqrt(std::min(1.0f, std::max(0.0f, light))) * kSteps;
        const int i = static_cast<int>(place);
        return table_[i] + (table_[i + 1] - table_[i]) * (place - static_cast<float>(i));
    }

private:
    static constexpr int kSteps = 1024;
    float table_[kSteps + 2];
};

// A look, ready for the light: what does not change from sample to sample.
struct Shade { float r, g, b, gloss, metal, opacity, body; };

struct Light {
    Vec3 forward, key;
    std::array<Shade, 256> shade;

    // Colour of a surface with this normal (length 1), all in linear light. Only the normal decides: the key light moves with the camera.
    void operator()(Vec3 n, const Shade& s, float* rgb) const {
        float facing = -dot(n, forward);
        if (facing < 0) n = -n, facing = -facing;  // nothing is left out for facing away: thin sheets have only one side in the files
        const Vec3 mirrored = forward + n * (2 * facing);
        const float sky = 0.5f + 0.5f * n.z, lit = std::max(0.0f, dot(n, key));
        const float around = mirrored.z > 0 ? 0.30f + 0.55f * std::sqrt(mirrored.z) : 0.06f + 0.10f * (1 + mirrored.z);
        const float rest = std::max(0.0f, 1 - facing), rest2 = rest * rest;
        const float edge = 0.04f + 0.576f * rest2 * rest2 * rest;
        const float mirror = s.gloss * (0.75f * s.metal + (1 - s.metal) * edge) * around;
        const float body = (0.22f + 0.22f * sky + 0.72f * lit) * s.body;
        float spot = std::max(0.0f, dot(mirrored, key));
        for (int i = 0; i < 5; ++i) spot *= spot;  // to the power of 32
        spot *= 0.35f * s.gloss;
        const float white = mirror * (1 - s.metal) + spot, own = body + mirror * s.metal;
        rgb[0] = s.r * own + white;
        rgb[1] = s.g * own + white;
        rgb[2] = s.b * own + white;
    }
};

// ---------------------------------------------------------------- one triangle on the sample grid
// The three edge functions as whole numbers; inside all three are above or equal to 0. A sample on an edge belongs to exactly one of the two neighbours.
struct Edges {
    int64_t dx[3], dy[3], at[3];  // steps to the next sample to the right and below; value at the first sample
    float share;                  // 1 / (twice the area)
    int left, right, top, bottom; // samples that can be hit
};

}  // namespace

struct Painter::Job {
    Camera camera;
    Canvas canvas;
    int columns, rows, bandCount;  // samples across and down
    float scale;                   // metres at depth 1 to steps of the grid
    Light light;
    const Curve* curve;
};

Camera cameraAt(Vec3 middle, float yaw, float elevation, float distance, float focal) {
    const float a = yaw * kPi / 180, e = elevation * kPi / 180;
    Camera c;
    c.forward = {std::sin(a) * std::cos(e), std::cos(a) * std::cos(e), -std::sin(e)};
    c.right = {std::cos(a), -std::sin(a), 0};
    c.up = cross(c.right, c.forward);
    c.eye = middle - c.forward * distance;
    c.focal = focal;
    return c;
}

Viewpoint::Viewpoint(Vec3 least, Vec3 most) : middle_((least + most) * 0.5f), half_((most - least) * 0.5f), radius_(std::max(length(half_), 1e-4f)) {}

float Viewpoint::fitting(float elevation, float shape) const {
    const float focal = 1 / std::tan(15 * kPi / 180);
    // for every yaw and corner: how far to the side, up and away from the middle
    std::array<Vec3, 24 * 8> corners;
    size_t n = 0;
    for (int yaw = 0; yaw < 360; yaw += 15) {
        const Camera c = cameraAt({}, static_cast<float>(yaw), elevation, 0, focal);
        for (int k = 0; k < 8; ++k) {
            const Vec3 p{k & 1 ? half_.x : -half_.x, k & 2 ? half_.y : -half_.y, k & 4 ? half_.z : -half_.z};
            corners[n++] = {std::fabs(dot(p, c.right)), std::fabs(dot(p, c.up)), dot(p, c.forward)};
        }
    }
    const auto fits = [&](float distance) {
        return std::all_of(corners.begin(), corners.end(), [&](Vec3 p) {
            const float depth = distance + p.z;
            return depth > 0 && p.x * focal <= 0.94f * shape * depth && p.y * focal <= 0.92f * depth;
        });
    };
    float little = 1.02f * radius_, enough = 40 * radius_;
    if (fits(little)) return little;
    for (int i = 0; i < 24; ++i) (fits((little + enough) / 2) ? enough : little) = (little + enough) / 2;
    return enough;
}

Camera Viewpoint::camera(float yaw, float elevation, float zoom, int width, int height) {
    const float shape = static_cast<float>(width) / static_cast<float>(height);
    if (elevation != fitElevation_ || shape != fitShape_) fit_ = fitting(elevation, shape), fitElevation_ = elevation, fitShape_ = shape;
    return cameraAt(middle_, yaw, elevation, std::max(fit_ * 1.45f / zoom, 0.6f * radius_), 1 / std::tan(15 * kPi / 180));
}

Painter::Painter(const Assembled& model, const Stop& stop) : own_(model.own) {
    Cut cut(stop);
    size_t vertices = 0, triangles = 0;
    for (const Placed& p : model.placed) vertices += model.geometries[p.geometry].at.size(), triangles += model.geometries[p.geometry].index.size() / 3;
    at_.reserve(vertices), normal_.reserve(vertices), index_.reserve(triangles * 3), look_.reserve(triangles);
    for (const Placed& p : model.placed) {
        if (cut()) return;
        const Geometry& g = model.geometries[p.geometry];
        const uint32_t first = static_cast<uint32_t>(at_.size());
        for (const Vec3 v : g.at) at_.push_back(apply(p.frame, v));
        for (const Vec3 n : g.normal) normal_.push_back(unit(turnedNormal(p.frame, n)));
        const std::vector<uint8_t>& look = model.look[p.geometry];
        for (size_t t = 0; t < look.size(); ++t) {
            if (look[t] == kGone) continue;
            for (size_t k = 0; k < 3; ++k) index_.push_back(first + g.index[3 * t + k]);
            look_.push_back(look[t]);
        }
    }
    whole_ = !cut();
}

void Painter::project(const Job& job, size_t first, size_t end) {
    const Camera& c = job.camera;
    const float middleX = static_cast<float>(job.columns) * kGrid / 2, middleY = static_cast<float>(job.rows) * kGrid / 2;
    const auto onGrid = [](float v) { return static_cast<int32_t>(std::lrintf(std::min(kGridLimit, std::max(-kGridLimit, v)))); };
    for (size_t i = first; i < end; ++i) {
        const Vec3 q = at_[i] - c.eye;
        const float depth = dot(q, c.forward);
        if (!(depth >= kNearest)) {
            corner_[i] = {0, 0, 0};
            continue;
        }
        const float close = 1 / depth;
        corner_[i] = {onGrid(middleX + dot(q, c.right) * close * job.scale), onGrid(middleY - dot(q, c.up) * close * job.scale), close};
    }
}

namespace {

// The samples whose centres lie between these two places on the grid.
inline int firstSample(int32_t from) { return (from + kGrid / 2 - 1) >> 8; }
inline int lastSample(int32_t to) { return (to - kGrid / 2) >> 8; }

template <class Corner> bool makeEdges(const Corner& a, const Corner& b, const Corner& c, int columns, int top, int bottom, Edges& e) {
    e.left = std::max(0, firstSample(std::min({a.x, b.x, c.x})));
    e.right = std::min(columns - 1, lastSample(std::max({a.x, b.x, c.x})));
    e.top = std::max(top, firstSample(std::min({a.y, b.y, c.y})));
    e.bottom = std::min(bottom, lastSample(std::max({a.y, b.y, c.y})));
    if (e.left > e.right || e.top > e.bottom) return false;
    const int64_t area = int64_t{b.x - a.x} * (c.y - a.y) - int64_t{b.y - a.y} * (c.x - a.x);
    if (area == 0) return false;
    const int64_t side = area < 0 ? -1 : 1;
    const int64_t x = int64_t{e.left} * kGrid + kGrid / 2, y = int64_t{e.top} * kGrid + kGrid / 2;
    const Corner* from[3] = {&b, &c, &a};
    const Corner* to[3] = {&c, &a, &b};  // the edge opposite of a, b, c: its function is the share of that corner
    for (int i = 0; i < 3; ++i) {
        const int64_t across = -side * (int64_t{to[i]->y} - from[i]->y), down = side * (int64_t{to[i]->x} - from[i]->x);
        e.at[i] = across * (x - from[i]->x) + down * (y - from[i]->y);
        e.dx[i] = across * kGrid;
        e.dy[i] = down * kGrid;
    }
    e.share = 1 / static_cast<float>(area * side);
    return true;
}

// Calls hit(row, column, share of b, share of c) for every sample inside.
template <class Hit> void eachSample(const Edges& e, const Hit& hit) {
    int64_t row[3] = {e.at[0], e.at[1], e.at[2]}, own[3];
    for (int i = 0; i < 3; ++i) own[i] = e.dx[i] > 0 || (e.dx[i] == 0 && e.dy[i] > 0) ? 0 : 1;  // whose edge it is
    for (int y = e.top; y <= e.bottom; ++y) {
        int64_t a = row[0] - own[0], b = row[1] - own[1], c = row[2] - own[2];
        bool inside = false;
        for (int x = e.left; x <= e.right; ++x, a += e.dx[0], b += e.dx[1], c += e.dx[2]) {
            if ((a | b | c) >= 0) {
                inside = true;
                hit(y, x, static_cast<float>(b + own[1]) * e.share, static_cast<float>(c + own[2]) * e.share);
            } else if (inside) {
                break;
            }
        }
        for (int i = 0; i < 3; ++i) row[i] += e.dy[i];
    }
}

}  // namespace

// Puts the triangles of one share into the lists of the bands they touch, in their order: first all bands of the opaque ones, then all of the windows.
void Painter::sort(const Job& job, Bins& bins, size_t first, size_t end) const {
    const int bandRows = kBandRows * job.canvas.samples;
    bins.kept.clear();
    bins.bands.clear();
    bins.start.assign(static_cast<size_t>(job.bandCount) * 2 + 1, 0);
    for (size_t t = first; t < end; ++t) {
        const Corner &a = corner_[index_[3 * t]], &b = corner_[index_[3 * t + 1]], &c = corner_[index_[3 * t + 2]];
        if (a.close == 0 || b.close == 0 || c.close == 0) continue;
        const int top = std::max(0, firstSample(std::min({a.y, b.y, c.y}))), bottom = std::min(job.rows - 1, lastSample(std::max({a.y, b.y, c.y})));
        if (top > bottom || firstSample(std::min({a.x, b.x, c.x})) > lastSample(std::max({a.x, b.x, c.x})) || std::min({a.x, b.x, c.x}) >= job.columns * kGrid || std::max({a.x, b.x, c.x}) < 0) continue;
        const int kind = look_[t] == kWindow ? job.bandCount : 0;
        const uint16_t from = static_cast<uint16_t>(kind + top / bandRows), to = static_cast<uint16_t>(kind + bottom / bandRows);
        bins.kept.push_back(static_cast<uint32_t>(t));
        bins.bands.push_back(from);
        bins.bands.push_back(to);
        for (int i = from; i <= to; ++i) ++bins.start[static_cast<size_t>(i) + 1];
    }
    for (size_t i = 1; i < bins.start.size(); ++i) bins.start[i] += bins.start[i - 1];
    bins.triangle.resize(bins.start.back());
    std::vector<uint32_t> fill(bins.start.begin(), bins.start.end() - 1);
    for (size_t k = 0; k < bins.kept.size(); ++k)
        for (int i = bins.bands[2 * k]; i <= bins.bands[2 * k + 1]; ++i) bins.triangle[fill[i]++] = bins.kept[k];
}

// A band of a fine picture can take 10 ms, so it asks in between as well.
void Painter::drawBand(const Job& job, int band, Band& b, uint32_t* out, Cut& cut) const {
    const int samples = job.canvas.samples, bandRows = kBandRows * samples, top = band * bandRows, rows = std::min(bandRows, job.rows - top);
    const size_t count = static_cast<size_t>(job.columns) * rows;
    b.close.assign(count, 0.0f);
    b.triangle.assign(count, kNothing);
    b.u.resize(count);
    b.v.resize(count);

    // what is nearest at every sample
    const auto each = [&](int list, const auto& work) {
        for (const Bins& bins : bins_)
            for (uint32_t i = bins.start[list]; i < bins.start[list + 1]; ++i) {
                if (i % 64 == 0 && cut()) return;
                const uint32_t t = bins.triangle[i];
                const Corner &p = corner_[index_[3 * t]], &q = corner_[index_[3 * t + 1]], &r = corner_[index_[3 * t + 2]];
                if (Edges e; makeEdges(p, q, r, job.columns, top, top + rows - 1, e)) work(t, p, q, r, e);
            }
    };
    each(band, [&](uint32_t t, const Corner& p, const Corner& q, const Corner& r, const Edges& e) {
        eachSample(e, [&](int y, int x, float u, float v) {
            const size_t k = static_cast<size_t>(y - top) * job.columns + x;
            const float close = p.close + u * (q.close - p.close) + v * (r.close - p.close);  // 1/depth is what runs evenly over the picture
            if (close > b.close[k]) b.close[k] = close, b.triangle[k] = t, b.u[k] = u, b.v[k] = v;
        });
    });

    // the light, for what can be seen
    struct Facet { Vec3 p, q, r, flat; bool even; };
    const auto facetOf = [&](uint32_t t) {
        const uint32_t *i = &index_[size_t{t} * 3];
        const auto none = [](Vec3 n) { return n.x == 0 && n.y == 0 && n.z == 0; };
        Facet f;
        f.even = none(normal_[i[0]]) || none(normal_[i[1]]) || none(normal_[i[2]]);
        if (f.even) f.flat = unit(cross(at_[i[1]] - at_[i[0]], at_[i[2]] - at_[i[0]]));
        else f.p = normal_[i[0]] * corner_[i[0]].close, f.q = normal_[i[1]] * corner_[i[1]].close, f.r = normal_[i[2]] * corner_[i[2]].close;
        return f;
    };
    const auto normalAt = [](const Facet& f, float u, float v) { return f.even ? f.flat : unit(f.p * (1 - u - v) + f.q * u + f.r * v); };
    b.colour.assign(count * 4, 0.0f);  // red, green, blue premultiplied by the fourth, the cover
    Facet facet{};
    uint32_t last = kNothing;
    for (size_t k = 0; k < count;) {
        if (cut()) return;
        for (const size_t end = k + job.columns; k < end; ++k) {  // one row of samples
            const uint32_t t = b.triangle[k];
            if (t == kNothing) continue;
            if (t != last) facet = facetOf(t), last = t;
            job.light(normalAt(facet, b.u[k], b.v[k]), job.light.shade[look_[t]], &b.colour[4 * k]);
            b.colour[4 * k + 3] = 1;
        }
    }
    if (cut()) return;
    // windows over it, in the order of the model; they hide nothing
    each(job.bandCount + band, [&](uint32_t t, const Corner& p, const Corner& q, const Corner& r, const Edges& e) {
        const Shade& s = job.light.shade[look_[t]];
        const Facet f = facetOf(t);
        eachSample(e, [&](int y, int x, float u, float v) {
            const size_t k = static_cast<size_t>(y - top) * job.columns + x;
            if (p.close + u * (q.close - p.close) + v * (r.close - p.close) <= b.close[k]) return;
            float rgb[3];
            job.light(normalAt(f, u, v), s, rgb);
            float* c = &b.colour[4 * k];
            for (int i = 0; i < 3; ++i) c[i] = c[i] * (1 - s.opacity) + rgb[i] * s.opacity;
            c[3] = c[3] * (1 - s.opacity) + s.opacity;
        });
    });

    // samples to picture points
    const float whole = static_cast<float>(samples * samples);
    for (int y = 0; y < rows / samples; ++y)
        for (int x = 0; x < job.canvas.width; ++x) {
            float sum[4] = {};
            for (int j = 0; j < samples; ++j)
                for (int i = 0; i < samples; ++i) {
                    const float* c = &b.colour[4 * (static_cast<size_t>(y * samples + j) * job.columns + x * samples + i)];
                    for (int n = 0; n < 4; ++n) sum[n] += c[n];
                }
            uint32_t& point = out[static_cast<size_t>(y) * job.canvas.width + x];
            point = 0;
            if (sum[3] <= 0) continue;
            const float cover = sum[3] / whole;
            const auto channel = [&](float light) { return static_cast<uint32_t>((*job.curve)(light / sum[3]) * cover * 255 + 0.5f); };
            point = static_cast<uint32_t>(cover * 255 + 0.5f) << 24 | channel(sum[0]) << 16 | channel(sum[1]) << 8 | channel(sum[2]);
        }
}

bool Painter::draw(const Camera& camera, const Canvas& canvas, uint32_t paint, Helpers& crew, std::vector<uint32_t>& out, const Stop& stop) {
    static const Curve curve;
    Job job{camera, canvas, canvas.width * canvas.samples, canvas.height * canvas.samples, 0, 0, {}, &curve};
    job.bandCount = (canvas.height + kBandRows - 1) / kBandRows;
    job.scale = camera.focal * static_cast<float>(job.rows) / 2 * kGrid;
    job.light.forward = camera.forward;
    job.light.key = unit(camera.right * -0.45f + camera.up * 0.62f - camera.forward * 0.64f);
    for (int i = 0; i < kLookCount + static_cast<int>(own_.size()); ++i) {
        const Surface& s = i < kLookCount ? surface(i) : own_[static_cast<size_t>(i) - kLookCount];
        const uint32_t c = i == kPaint ? paint : s.colour;
        job.light.shade[i] = {toLinear(c >> 16), toLinear(c >> 8), toLinear(c), s.gloss, s.metal, s.opacity, 1 - 0.7f * s.metal};
    }

    const auto shares = [](size_t all) { return static_cast<int>(std::clamp<size_t>(all / 8192, 1, 64)); };
    const auto share = [](size_t all, int part, int parts) { return all * part / parts; };
    Cut cut(stop);
    corner_.resize(at_.size());
    const int vertexShares = shares(at_.size()), triangleShares = shares(look_.size());
    crew.share(vertexShares, [&](int i, int) {
        if (!cut()) project(job, share(at_.size(), i, vertexShares), share(at_.size(), i + 1, vertexShares));
    });
    if (cut()) return false;  // what comes next relies on the whole of what came before
    bins_.resize(triangleShares);
    crew.share(triangleShares, [&](int i, int) {
        if (!cut()) sort(job, bins_[i], share(look_.size(), i, triangleShares), share(look_.size(), i + 1, triangleShares));
    });
    if (cut()) return false;
    out.resize(static_cast<size_t>(canvas.width) * canvas.height);
    bands_.resize(static_cast<size_t>(crew.most()) + 1);
    crew.share(job.bandCount, [&](int band, int who) {
        if (!cut()) drawBand(job, band, bands_[who], out.data() + static_cast<size_t>(band) * kBandRows * canvas.width, cut);
    });
    if (canvas.width > Canvas().width) bands_ = {};  // a fine picture comes once, when the model rests: 16 MB are not kept for the next one
    return !cut();
}

}  // namespace studio
