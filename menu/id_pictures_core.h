#pragma once
// The picture on the identity card, without the game: whose there can be, which piece of the screen is taken, and whether the picture is one to
// keep. Used by id_pictures.inc, tested by tests/idpicturestest.cpp.
//
// Only Lucia and Jason, one each. The picture is a placeholder until there is a better way, and the card says so on it. It has to have a plain
// ground: that is looked for in the picture itself, at both sides of the head. A street behind it: no picture, and the card keeps its sign.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace vinco::idpic {
constexpr int kWide = 300, kHigh = 360;                 // five to six, as the place on the card
constexpr float kTall = 0.34f, kOver = 0.04f;           // m: the piece is so high, its middle so far over the bone of the head
constexpr const char* kWord = "\x01""face:";            // what the phone asks its pictures for; no mod can write it into a page

constexpr const char* const kWho[] = {"jason", "lucia"};  // as bodyWho() counts
inline int whoOf(std::string_view s) { return s == kWho[0] ? 0 : s == kWho[1] ? 1 : -1; }

// "jason-3.jpg"; in the release test "test-jason-3.jpg", so the player's own is neither shown nor touched there. 0: another file.
inline std::string fileOf(int who, uint32_t number, bool test) { return std::string(test ? "test-" : "") + kWho[who] + "-" + std::to_string(number) + ".jpg"; }
inline uint32_t numberIn(std::string_view name, int who, bool test) {
    const std::string front = std::string(test ? "test-" : "") + kWho[who] + "-";
    constexpr std::string_view kEnd = ".jpg";
    if (name.size() <= front.size() + kEnd.size() || name.size() > front.size() + kEnd.size() + 8 || name.substr(0, front.size()) != front || name.substr(name.size() - kEnd.size()) != kEnd) return 0;
    uint32_t n = 0;
    for (const char c : name.substr(front.size(), name.size() - front.size() - kEnd.size())) {
        if (c < '0' || c > '9') return 0;
        n = n * 10 + static_cast<uint32_t>(c - '0');
    }
    return n;
}

struct Piece { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };  // pixels; w 0: it is not whole in the picture
// The game's thread counts the pixels Windows has scaled, the copy counts the real ones: at 200 % the piece lay twice too far up and left, on the
// bare wall (2026-12-30). FROM, TO: the window in both.
inline Piece scaled(const Piece& p, float fromW, float fromH, float toW, float toH) {
    if (fromW < 1.f || fromH < 1.f || toW < 1.f || toH < 1.f) return {};
    const float x = toW / fromW, y = toH / fromH;
    return {p.x * x, p.y * y, p.w * x, p.h * y};
}
// CX, CY: the middle of the piece; PERMETRE: so many pixels are a metre there.
inline Piece pieceOf(float cx, float cy, float perMetre, float wide, float high) {
    const float h = perMetre * kTall, w = h * static_cast<float>(kWide) / static_cast<float>(kHigh);
    const Piece p{cx - w / 2.f, cy - h / 2.f, w, h};
    const bool whole = std::isfinite(p.x) && std::isfinite(p.y) && p.x >= 0.f && p.y >= 0.f && p.x + w <= wide && p.y + h <= high;
    return whole && w >= 320.f && h <= high * 0.95f ? p : Piece{};  // under 320 pixels nothing is copied (release_shot.h)
}
inline bool meets(const Piece& a, const Piece& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
inline bool still(const Piece& a, const Piece& b) { return a.w > 0.f && b.w > 0.f && std::fabs(a.x - b.x) < a.w * 0.05f && std::fabs(a.y - b.y) < a.h * 0.05f; }

enum class Is { good, nothing, dark, bright, busy };
inline const char* wordOf(Is i) {
    constexpr const char* const kSaid[] = {"", "there was no picture", "it is too dark", "it is too bright", "there is no plain ground behind you"};
    return kSaid[static_cast<size_t>(i)];
}
struct Look { Is is = Is::nothing; float face = 0.f, left = 0.f, right = 0.f, rough = 0.f, colour = 0.f, ground[3] = {}, skin = 0.f; };  // the light of the face and of both sides, 0 to 255; the ground: blue, green, red; skin: how uneven the face is
// PX: three bytes a pixel, blue first.
inline Look lookOf(const uint8_t* px, int w, int h, int stride) {
    Look l;
    if (!px || w < 60 || h < 72 || stride < w * 3) return l;
    struct Part { float light = 0.f, rough = 0.f, colour = 0.f, mean[3] = {}; };
    const auto part = [&](float x0, float x1, float y0, float y1) {
        double sum[3] = {}, light = 0, square = 0;
        size_t n = 0;
        for (int y = static_cast<int>(y0 * static_cast<float>(h)); y < static_cast<int>(y1 * static_cast<float>(h)); ++y)
            for (int x = static_cast<int>(x0 * static_cast<float>(w)); x < static_cast<int>(x1 * static_cast<float>(w)); ++x, ++n) {
                const uint8_t* p = px + static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x) * 3;
                const double v = (p[0] * 7 + p[1] * 72 + p[2] * 21) / 100.0;
                for (int c = 0; c < 3; ++c) sum[c] += p[c];
                light += v, square += v * v;
            }
        const double many = static_cast<double>(std::max<size_t>(1, n)), mean = light / many;
        const auto [lo, hi] = std::minmax({sum[0], sum[1], sum[2]});
        return Part{static_cast<float>(mean), static_cast<float>(std::sqrt(std::max(0.0, square / many - mean * mean))), static_cast<float>((hi - lo) / many),
                    {static_cast<float>(sum[0] / many), static_cast<float>(sum[1] / many), static_cast<float>(sum[2] / many)}};
    };
    const Part face = part(0.35f, 0.65f, 0.35f, 0.70f), left = part(0.f, 0.08f, 0.03f, 0.50f), right = part(0.92f, 1.f, 0.03f, 0.50f);
    l.face = face.light, l.left = left.light, l.right = right.light, l.rough = std::max(left.rough, right.rough), l.colour = std::max(left.colour, right.colour), l.skin = face.rough;
    for (int c = 0; c < 3; ++c) l.ground[c] = (left.mean[c] + right.mean[c]) / 2.f;
    // A low sun makes the white wall yellow: 60 to 91 on the evening of 2026-12-30. That is light and no ground of another colour; evened() takes it out.
    const float most = l.ground[2] >= l.ground[1] && l.ground[1] >= l.ground[0] ? 135.f : 40.f;
    l.is = l.face < 45.f ? Is::dark : l.face > 225.f ? Is::bright : l.rough > 14.f || l.colour > most || std::fabs(l.left - l.right) > 45.f || std::min(l.left, l.right) < 40.f ? Is::busy : Is::good;
    // Nobody in it: the middle is as even, as light and of the same colour as the ground.
    const float tint = (face.mean[2] - face.mean[0]) - (l.ground[2] - l.ground[0]);
    if (l.is == Is::good && l.skin < 10.f && std::fabs(l.face - (l.left + l.right) / 2.f) < 14.f && std::fabs(tint) < 15.f) l.is = Is::nothing;
    return l;
}
// The colour of the light goes out of the picture: the wall is grey then, whatever the hour.
inline void evened(uint8_t* px, int w, int h, int stride, const Look& l) {
    if (!px || w < 1 || h < 1 || stride < w * 3 || l.is != Is::good) return;
    const float light = (l.ground[0] * 7.f + l.ground[1] * 72.f + l.ground[2] * 21.f) / 100.f;
    float gain[3];
    for (int c = 0; c < 3; ++c) gain[c] = std::clamp(light / std::max(1.f, l.ground[c]), 0.5f, 3.f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w * 3; ++x) {
            uint8_t& v = px[static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x)];
            v = static_cast<uint8_t>(std::clamp(static_cast<float>(v) * gain[x % 3] + 0.5f, 0.f, 255.f));
        }
}
}  // namespace vinco::idpic
