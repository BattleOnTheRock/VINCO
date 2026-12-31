// Whole vehicles and whole weapons out of their parts: wheels on their hubs, a bed on its pickup, a barrel in its socket.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "game_files.h"
#include "looks.h"
#include "model.h"
#include "model_index.h"
#include "pieces.h"
#include "together.h"

namespace studio {

struct Placed { int geometry = 0; Frame frame; };
// Parts that were read, so that changing one of them reads only that one. The oldest go when there is more than kMostKept; what is in use now always stays.
class Kept {
public:
    static constexpr size_t kMostKept = 96 * 1024 * 1024;  // bytes, about
    const Drawable* find(uint64_t key);
    const Drawable& put(uint64_t key, Drawable&& drawable);
    void tidy();   // before new ones are read: from now on only what is asked for again counts as in use
    void trim();
    size_t bytes() const { return bytes_; }
    size_t count() const { return rows_.size(); }

private:
    struct Row { uint64_t key; size_t bytes; uint32_t used; std::unique_ptr<Drawable> drawable; };
    std::vector<Row> rows_;
    size_t bytes_ = 0;
    uint32_t now_ = 0;
};
// Geometries that lie elsewhere: in Assembled::owned, or in what loadPieces was given.
class Shapes {
public:
    const Geometry& operator[](size_t i) const { return *at_[i]; }
    size_t size() const { return at_.size(); }
    void add(const Geometry& g) { at_.push_back(&g); }

private:
    std::vector<const Geometry*> at_;
};
struct Assembled {
    Shapes geometries;
    std::vector<std::vector<uint8_t>> look;  // per geometry: one Look per triangle, or kGone
    std::vector<Placed> placed;              // a wheel's geometries stand here once per wheel
    std::vector<Surface> own;                // what look kLookCount and those behind it are
    Vec3 least, most;                        // the corners of the box of all placed triangles
    int wheels = 0, parts = 0;               // hubs that got a wheel; models an item consists of, the root counted
    bool loose = false;                      // a part of an item sits on something that is not there, and is left out
    std::shared_ptr<Kept> owned;
};

// bed, rim and tyre may be null. When `stop` says so, here and below, what comes back is not whole: give it one that stays at its yes and ask it afterwards.
// Changes: what the owner fitted, and the bones whose part of the body is not drawn for it (hashes, see boneHash). A bone the body does not have leaves its part out.
// bone: hash of the bone it sits on, 0: the middle of a vehicle, or the socket of a weapon that is named like the part's plug
struct Lent { const Drawable* drawable; uint32_t bone = 0; const uint32_t* zone = nullptr; uint8_t tone = 0; };
struct Changes {
    std::vector<Lent> parts;
    std::vector<uint32_t> hidden;
    const Drawable *rimRear = nullptr, *tyreRear = nullptr;  // null: the same as in front
    uint32_t rimColour = 0;                            // as a zone of VsPiece, 0: as they leave the shop
};
// Takes over what it is given, but not what stands in `changes`: that has to live as long as what comes back.
Assembled assembleVehicle(Drawable body, Drawable* bed, Drawable* rim, Drawable* tyre, const Stop& stop = {}, const Changes* changes = nullptr);
uint32_t boneHash(const std::string& name);

struct ItemPart { Drawable drawable; uint8_t tone = 0; uint32_t zone[8] = {}; uint32_t bone = 0; };  // zone: as in VsPiece; without colours the tone counts
// The first part is the root. Items lie so that the muzzle points to +x and their right side to -y. In any order: a part can wait for the one that has its socket.
Assembled assembleItem(std::vector<ItemPart> parts, const Stop& stop = {});

// Reads and assembles model number `model` of the index. False: `why`, or empty when `stop` said so.
bool loadModel(const Archives& archives, const Index& index, int model, Helpers& crew, Assembled& out, const Stop& stop, std::string& why);

// The same with the parts that are fitted now; `out` points into `kept` and is only good until the next call. model: number in the index, or -1 for a weapon that is made of its pieces alone.
bool loadPieces(const Archives& archives, const Index& index, int model, const std::vector<VsPiece>& pieces, Kept& kept, Helpers& crew, Assembled& out, const Stop& stop, std::string& why);

}  // namespace studio
