// Draws an assembled model as a picture: own camera, own light, no graphics card.
#pragma once
#include <cstdint>
#include <vector>

#include "assemble.h"
#include "space.h"
#include "together.h"

namespace studio {

// Where the camera stands. right, up and forward are the picture's axes, each of length 1.
struct Camera {
    Vec3 eye, right, up, forward;
    float focal = 1;  // 1 / tan of half the vertical angle of view
};

// yaw 0 from behind (vehicles) or muzzle to the right (weapons), 90 nose to the left; elevation above 0 from above. Degrees.
Camera cameraAt(Vec3 middle, float yaw, float elevation, float distance, float focal);

// The camera of the studios: 30 degrees, as near as a zoom of 1.45 allows without cutting the model off at any yaw, so nothing pumps while it turns.
class Viewpoint {
public:
    Viewpoint(Vec3 least, Vec3 most);
    Camera camera(float yaw, float elevation, float zoom, int width, int height);

private:
    float fitting(float elevation, float shape) const;  // the smallest distance at which the box fits for every yaw
    Vec3 middle_, half_;
    float radius_, fitElevation_ = 1000, fitShape_ = 0, fit_ = 0;
};

struct Canvas { int width = 800, height = 440, samples = 2; };  // samples: per side of a picture point, 1 or 2

class Painter {
public:
    // Copies the model. When `stop` says so, it is not whole and must not be drawn.
    explicit Painter(const Assembled& model, const Stop& stop = {});
    bool whole() const { return whole_; }

    // `out` gets width * height points: BGRA, alpha premultiplied, rows from the top. paint: RRGGBB.
    // The result does not depend on how many the crew are. False: `stop` said so.
    bool draw(const Camera& camera, const Canvas& canvas, uint32_t paint, Helpers& crew, std::vector<uint32_t>& out, const Stop& stop);

    size_t triangles() const { return look_.size(); }

private:
    struct Corner { int32_t x, y; float close; };                // on the sample grid in 1/256; close: 1 / depth, 0 when too near to draw
    struct Bins { std::vector<uint32_t> kept, start, triangle; std::vector<uint16_t> bands; };  // triangles of one share by kind and band
    struct Band { std::vector<float> close, u, v, colour; std::vector<uint32_t> triangle; };    // the samples of one band

    struct Job;
    void project(const Job& job, size_t first, size_t end);
    void sort(const Job& job, Bins& bins, size_t first, size_t end) const;
    void drawBand(const Job& job, int band, Band& b, uint32_t* out, Cut& cut) const;

    // the whole model, every wheel at its place
    std::vector<Vec3> at_, normal_;
    std::vector<uint32_t> index_;
    std::vector<uint8_t> look_;
    std::vector<Surface> own_;
    bool whole_ = false;
    // kept from picture to picture, so that turning does not ask for memory again
    std::vector<Corner> corner_;
    std::vector<Bins> bins_;
    std::vector<Band> bands_;
};

}  // namespace studio
