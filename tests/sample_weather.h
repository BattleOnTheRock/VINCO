// The weather of the made-up game (sample_image.h): clear, nothing on its way, early spring, free roam and nothing that holds the weather.
// The menu reads it as in the game: the list of kinds, the two that are mixed, the season, the player's story. What the menu asks natives for
// (the hour, the month, the wind) is no part of it: tools/make_gallery.py names those in the steps of its walks.
#pragma once
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

#include "../menu/game/image.h"
#include "sample_image.h"

namespace vinco::sample {

class Weather {  // never moved or freed while the image is there: its lists lie in here
public:
    static constexpr uint32_t kNow = 0xCF3A0F21;  // am_clear, "Clear"
    bool put(Image& image) {
        kinds_.clear();
        int32_t now = -1;
        for (const uint32_t hash : kHashes) {
            if (hash == kNow) now = static_cast<int32_t>(kinds_.size());
            kinds_.push_back({hash, {}, address(&snow_), {}});
        }
        bool ok = now >= 0;
        const auto data = [&](uint32_t rva, auto value) { ok = image.data(rva, &value, sizeof value) && ok; };
        for (std::size_t i = 0; i < image::kLinkCount; ++i) {  // the way to each value, as the game's own instructions name it
            const auto& s = image::kLinks[i].build[0];
            data(s.rva + s.distanceAt, static_cast<int32_t>(static_cast<int64_t>(s.target) - s.rva - s.length));
        }
        data(0xAB45EB8, address(kinds_.data())), data(0xAB45E80, static_cast<uint32_t>(kinds_.size()));
        data(0xAB46190, now), data(0xAB46194, now), data(0xAB46198, 0.f);  // the two kinds that are mixed, and how far
        for (const uint32_t none : {0xAB461CCu, 0xAB46418u, 0xAB461B0u, 0xAB461E8u}) data(none, int32_t{-1});  // forced, overridden, timed, by a script
        for (std::size_t s = 0; s < std::size(seasons_); ++s) {
            seasons_[s] = {0x5EA50000u + static_cast<uint32_t>(s), 0, address(parts_[s]), 2, {}};
            for (uint32_t p = 0; p < 2; ++p) parts_[s][p].hash = 0x9A270000u + p;
        }
        data(0xAB46538, address(seasons_)), data(0xAB46540, static_cast<uint16_t>(std::size(seasons_)));
        data(0xAB46548, uint32_t{1}), data(0xAB4654C, uint32_t{0});  // the second season, its first half
        facts_[0].hash = 0x63F7F2EB;                                  // as far as the story is there
        data(0x9DF7A30, address(facts_)), data(0x9DF7A28, static_cast<uint32_t>(std::size(facts_)));
        data(0x98F84A8, uint8_t{0}), data(0x9E40E38, uint8_t{0}), data(0x856E340, address(preset_));  // no mission, no activity, no light of one
        return ok;
    }

private:
    static constexpr uint32_t kHashes[] = {
#define VH_WEATHER(hash, name) hash,
#include "../menu/features/weather_names.inc"
#undef VH_WEATHER
    };
    struct Snow { uint8_t before[0x1C]; float much; } snow_{};
    struct Kind { uint32_t hash; uint8_t rest[0x24]; uint64_t snow; uint8_t end[8]; };
    struct Season { uint32_t hash, free; uint64_t parts; uint16_t count; uint8_t rest[6]; } seasons_[4]{};
    struct Part { uint32_t hash; uint8_t rest[0x24]; } parts_[4][2]{};
    struct Fact { uint32_t hash, more[2]; } facts_[8]{};
    static_assert(sizeof(Kind) == 0x38 && sizeof(Season) == 0x18 && sizeof(Part) == 0x28 && sizeof(Fact) == 12, "as the game has them");
    std::vector<Kind> kinds_;
    uint32_t preset_[2]{};
    static uint64_t address(const void* p) { return reinterpret_cast<uint64_t>(p); }
};

}  // namespace vinco::sample
