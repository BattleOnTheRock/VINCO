// Weapons and vehicles with the parts they carry: the menu's tables (menu/features/studio_parts.h) and what the module makes of them.
//   partstest [--game-dir <folder>] [--out <folder>] [--all] [w:<weapon>[,<part>...] | c:<vehicle>[,<part>...] ...]
// Without the game's files only the tables are looked at. --all: every weapon with every part that changes it (minutes).
// --out: pictures of the ones that are named, 1920 x 1080 and 3840 x 2160. They show the game's models: never into the repository.
#include "support/check.h"
#include "../menu/features/studio_parts.h"
#include "pictures.h"
#include "times.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>
#include <sstream>

#include "assemble.h"
#include "draw.h"
#include "game_files.h"
#include "together.h"

namespace fs = std::filesystem;
namespace sp = vinco::studioparts;
using namespace studio;
using times::Clock;
using times::msSince;
using vtest::check;

namespace {

const Stop kNever = [] { return false; };
using Items = std::vector<uint32_t>;

constexpr uint32_t kRifle = 0x298D4E30, kMuzzle = 0x9BA8A4F5, kSuppressor = 0xF70AEB6B, kOptic = 0x8D379DBB;
constexpr int kLoose = 2;  // the rag of the petrol bomb, and the inside of one magazine

Items without(Items items, uint32_t gone) { return items.erase(std::remove(items.begin(), items.end(), gone), items.end()), items; }
Items with(Items items, uint32_t more) { return items.push_back(more), items; }
std::set<uint64_t> keysOf(const std::vector<VsPiece>& pieces) {
    std::set<uint64_t> out;
    for (const VsPiece& p : pieces) if (p.kind != kVsHide) out.insert(p.key);
    return out;
}
size_t kinds(const std::vector<VsPiece>& pieces, uint8_t kind) { return static_cast<size_t>(std::count_if(pieces.begin(), pieces.end(), [&](const VsPiece& p) { return p.kind == kind; })); }

void tables() {
    const sp::Counts n = sp::counts();
    std::printf("%d models, %d weapons, %d parts that change one, %d finishes of parts, %d parts of vehicles, %d vehicles\n", n.models, n.weapons, n.weaponParts, n.finishes, n.vehicleParts, n.vehicles);
    check("as many as the tool found", n.models > 13000 && n.weapons == 125 && n.weaponParts > 1300 && n.vehicleParts > 10000 && n.vehicles == 336);
    const Items sold = sp::soldWith(kRifle);
    const auto whole = sp::weapon(kRifle, sold).pieces;
    check("a rifle as it is sold: its body and the parts on it", sold.size() == 10 && whole.size() > 9 && whole[0].kind == kVsRoot && kinds(whole, kVsPart) == whole.size() - 1, std::to_string(whole.size()));
    check("nothing on it: the bare body, and the cartridge and the follower that no rule asks about", sp::weapon(kRifle, {}).pieces.size() == 3);
    const auto off = sp::weapon(kRifle, without(sold, kMuzzle)).pieces;
    check("a part taken off is gone, the rest stays", off.size() == whole.size() - 1);
    const auto quiet = sp::weapon(kRifle, with(without(sold, kMuzzle), kSuppressor)).pieces;
    check("a suppressor in place of the muzzle", quiet.size() == whole.size() && keysOf(quiet) != keysOf(whole));
    const auto same = sp::weapon(kRifle, sold).pieces;
    check("put back it is as before", same.size() == whole.size() && std::memcmp(same.data(), whole.data(), same.size() * sizeof(VsPiece)) == 0);
    const auto optic = sp::weapon(kRifle, with(sold, kOptic)).pieces;
    check("an optic takes the rear sight's handle away", optic.size() == whole.size() && keysOf(optic) != keysOf(whole), std::to_string(optic.size()));
    check("a part that nobody knows changes nothing", sp::weapon(kRifle, with(sold, 0x12345678)).pieces.size() == whole.size() && sp::weapon(kRifle, with(sold, 0x12345678)).unknown == 1 && !sp::changesWeapon(kRifle, 0x12345678));
    check("a weapon that nobody knows has no pieces", sp::weapon(0x12345678, sold).pieces.empty() && sp::soldWith(0x12345678).empty() && !sp::hasWeapon(0x12345678));
    for (const uint32_t w : {0x7F0243FEu, 0xA13BCF8Eu, 0xE33BF980u})  // not in the module's index
        check("one of the three that had no model has one", sp::hasWeapon(w) && !sp::weapon(w, sp::soldWith(w)).pieces.empty());
    bool coloured = true;
    for (const VsPiece& p : whole) coloured &= std::any_of(p.zone, p.zone + 8, [](uint32_t c) { return c != 0; });
    check("every part of the rifle has its colours", coloured);
    bool seen = true;
    for (const VsPiece& p : whole) for (const uint32_t c : p.zone) seen &= !c || ((c >> 16 & 255) >= 36 && (c >> 8 & 255) >= 36 && (c & 255) >= 36);
    check("and none is as dark as the stage", seen);

    const uint32_t car = boneHash("buffalo");
    check("a vehicle without a list of parts", sp::hasVehicle(car) && !sp::hasVehicle(0x12345678) && sp::vehicle(0x12345678, {}).pieces.empty());
}

struct Wish { bool car; std::string name; uint32_t what; Items items; std::wstring id; };

struct Made { Assembled model; double read = 0; };
bool make(const Archives& archives, const Index& index, const Wish& w, const std::vector<VsPiece>& pieces, Kept& kept, Helpers& crew, Made& out, std::string& why) {
    const auto t = Clock::now();
    const bool good = loadPieces(archives, index, w.car ? findModel(index, w.id.c_str()) : -1, pieces, kept, crew, out.model, kNever, why);
    out.read = msSince(t);
    return good;
}

// The parts of a weapon that hang on nothing although they have a plug or name a bone. Cartridges, loaders and balls have neither: the game puts
// them somewhere when they are needed, and here they are left out.
std::string looseOnes(Kept& kept, const std::vector<VsPiece>& pieces) {
    std::set<uint32_t> bones;
    for (const VsPiece& p : pieces) if (const Drawable* d = kept.find(p.key)) for (const Bone& b : d->bones) bones.insert(boneHash(b.name));
    std::ostringstream out;
    for (size_t i = 1; i < pieces.size(); ++i) {
        const Drawable* d = kept.find(pieces[i].key);
        std::string plugs;
        bool fits = pieces[i].bone && bones.count(pieces[i].bone);
        if (d) for (const Bone& b : d->bones) if (b.name.rfind("aap_", 0) == 0) plugs += " " + b.name, fits |= bones.count(boneHash("w" + b.name.substr(1))) != 0;
        if (!fits && (pieces[i].bone || !plugs.empty())) out << " " << std::hex << pieces[i].key << plugs;
    }
    return out.str();
}

std::vector<uint32_t> onStage(const Picture& p) {  // the module's picture over the ground of the studios
    std::vector<uint32_t> out(p.points.size());
    for (size_t i = 0; i < out.size(); ++i) {
        uint32_t q = 0xFF000000;
        for (int s = 0; s < 24; s += 8) q |= static_cast<uint32_t>(std::min(255.0f, over(p.points[i], 0xFF172231, s, true))) << s;
        out[i] = q;
    }
    return out;
}

}  // namespace

int main(int count, char** args) {
    std::string game;
    fs::path out;
    bool all = false;
    std::vector<Wish> wishes;
    if (char* exe = nullptr; _dupenv_s(&exe, nullptr, "VINCO_GAME_EXE") == 0 && exe) {
        game = fs::path(exe).parent_path().string();
        std::free(exe);
    }
    for (int i = 1; i < count; ++i) {
        const std::string a = args[i];
        if (a == "--game-dir" && i + 1 < count) game = args[++i];
        else if (a == "--out" && i + 1 < count) out = args[++i];
        else if (a == "--all") all = true;
        else if (a.size() > 2 && a[1] == ':') {
            Wish w{a[0] == 'c', {}, 0, {}, {}};
            std::stringstream s(a.substr(2));
            std::string cell;
            std::getline(s, w.name, ',');
            w.what = w.car ? boneHash(w.name) : static_cast<uint32_t>(std::strtoul(w.name.c_str(), nullptr, 16));
            while (std::getline(s, cell, ',')) {
                if (cell == "sold") w.items = sp::soldWith(w.what);
                else if (cell[0] == '-') w.items = without(w.items, static_cast<uint32_t>(std::strtoul(cell.c_str() + 1, nullptr, 16)));
                else w.items.push_back(static_cast<uint32_t>(std::strtoul(cell.c_str(), nullptr, 16)));
            }
            w.id = (w.car ? L"cars/" : L"items/") + std::wstring(w.name.begin(), w.name.end());
            wishes.push_back(std::move(w));
        } else return std::puts("partstest: see the head of partstest.cpp"), 2;
    }
    tables();
    const Index& index = builtIndex();
    Archives archives;
    if (game.empty() || !archives.open(fs::path(game).wstring())) {
        std::puts("partstest: the pictures are skipped: the game's files are not here (VINCO_GAME_EXE or --game-dir)");
        return vtest::finish("partstest");
    }
    if (!check("the game's files fit the index", filesFit(archives, index))) return vtest::finish("partstest");
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    Helpers crew(helpersHere());
    std::string why;

    {   // on and off: what is common is read once, and the same set gives the same model
        Kept kept;
        const Items sold = sp::soldWith(kRifle);
        const Wish rifle{false, "298D4E30", kRifle, sold, L"items/298D4E30"};
        Made first, off, again;
        const auto pieces = sp::weapon(kRifle, sold).pieces;
        check("the rifle can be read", make(archives, index, rifle, pieces, kept, crew, first, why), why);
        check("and every part found its socket but the cartridge, which has none", first.model.parts == static_cast<int>(pieces.size()) - 1 && looseOnes(kept, pieces).empty(), std::to_string(first.model.parts) + " of " + std::to_string(pieces.size()) + looseOnes(kept, pieces));
        const size_t models = kept.count();
        check("without its muzzle", make(archives, index, rifle, sp::weapon(kRifle, without(sold, kMuzzle)).pieces, kept, crew, off, why) && off.model.placed.size() < first.model.placed.size() && off.model.parts == first.model.parts - 1, why);
        check("nothing was read for that", kept.count() == models);
        check("with it again, as before", make(archives, index, rifle, pieces, kept, crew, again, why) && again.model.placed.size() == first.model.placed.size() && again.model.most.x == first.model.most.x, why);
        std::vector<VsPiece> mixed = pieces;
        std::reverse(mixed.begin() + 1, mixed.end());
        check("the order of the parts does not matter", make(archives, index, rifle, mixed, kept, crew, again, why) && again.model.parts == first.model.parts, why);
        auto missing = pieces;
        missing[2].page += 7;
        Kept empty;
        check("a part whose model is not there is left out, the rest is shown", make(archives, index, rifle, missing, empty, crew, again, why) && again.model.parts < first.model.parts && again.model.parts > 1, why);
        missing = pieces;
        missing[0].key ^= 1;
        Kept other;
        check("without its body there is no weapon, and a reason", !make(archives, index, rifle, missing, other, crew, again, why) && !why.empty());
    }
    {   // the memory: many weapons one behind the other
        Kept kept;
        size_t most = 0;
        int n = 0;
        for (const uint32_t w : {kRifle, 0x5DD5E66Du, 0x9B877501u, 0xD20C3144u, 0x77080F3Eu, 0xD1882243u, 0xF2FB85F4u, 0x2F824957u, 0xF6F083A9u, 0x62315124u}) {
            Made m;
            const Wish wish{false, "", w, {}, L"items/00000000"};
            n += make(archives, index, wish, sp::weapon(w, sp::soldWith(w)).pieces, kept, crew, m, why);
            most = std::max(most, kept.bytes());
        }
        std::printf("kept at most: %.1f MB\n", static_cast<double>(most) / 1048576);
        check("ten weapons in a row, and what is kept stays bounded", n == 10 && most <= Kept::kMostKept);
    }

    if (all) {
        int weapons = 0, loose = 0, bad = 0, sets = 0;
        double slowest = 0;
        for (int i = index.vehicleCount; i < modelCount(index); ++i) {
            const std::string id = idOf(index, i);
            const uint32_t w = static_cast<uint32_t>(std::strtoul(id.c_str() + 6, nullptr, 16));
            const auto pieces = sp::weapon(w, sp::soldWith(w)).pieces;
            Kept kept;
            Made m;
            const Wish wish{false, id, w, {}, {}};
            ++sets;
            if (!make(archives, index, wish, pieces, kept, crew, m, why)) { ++bad, std::printf("  %s: %s\n", id.c_str(), why.c_str()); continue; }
            ++weapons, slowest = std::max(slowest, m.read);
            if (const std::string lost = looseOnes(kept, pieces); !lost.empty()) ++loose, std::printf("  %s: no socket for%s\n", id.c_str(), lost.c_str());
        }
        // every part that changes a weapon, tried on alone in its place on the weapon as it is sold
        size_t tried = 0, homeless = 0;
        for (const uint32_t w : {kRifle, 0x5DD5E66Du, 0x9B877501u, 0xD20C3144u, 0x5875B5DCu, 0xF238661Cu, 0x2F824957u}) {
            Kept kept;
            for (const uint32_t item : sp::partsOf(w)) {
                const auto pieces = sp::weapon(w, with(sp::soldWith(w), item)).pieces;
                const Wish wish{false, "", w, {}, {}};
                Made m;
                ++tried;
                if (!make(archives, index, wish, pieces, kept, crew, m, why)) ++bad;
                if (const std::string lost = looseOnes(kept, pieces); !lost.empty()) ++homeless, std::printf("  %08X with %08X: no socket for%s\n", w, item, lost.c_str());
                slowest = std::max(slowest, m.read);
            }
        }
        std::printf("%zu parts tried on seven weapons, %zu without a socket\n", tried, homeless);
        std::printf("%d weapons as they are sold, %d with a part that found no socket, %d not readable, slowest %.1f ms\n", weapons, loose, bad, slowest);
        check("every weapon can be read", bad == 0);
        check("every part with a plug has its socket, but for two", loose <= kLoose, std::to_string(loose));
    }

    if (!out.empty()) fs::create_directories(out);
    std::map<std::string, int> numbers;
    for (const Wish& w : wishes) {
        const auto pieces = w.car ? sp::vehicle(w.what, w.items).pieces : sp::weapon(w.what, w.items).pieces;
        Kept kept;
        Made m;
        std::string name = (w.car ? "car-" : "weapon-") + w.name;
        name += "-" + std::to_string(numbers[name]++);
        if (!check(name + " can be made", make(archives, index, w, pieces, kept, crew, m, why), why)) continue;
        Made second;
        make(archives, index, w, pieces, kept, crew, second, why);
        size_t triangles = 0;
        for (const Placed& p : m.model.placed) triangles += m.model.geometries[static_cast<size_t>(p.geometry)].index.size() / 3;
        std::printf("%s: %zu pieces, %zu triangles, %d parts, %d wheels, %zu colours, read %.1f ms, again %.1f ms, kept %.1f MB\n", name.c_str(), pieces.size(), triangles, m.model.parts, m.model.wheels, m.model.own.size(), m.read,
                    second.read, static_cast<double>(kept.bytes()) / 1048576);
        Painter painter(m.model, kNever);
        Viewpoint viewpoint(m.model.least, m.model.most);
        const float yaws[3] = {w.car ? 145.0f : 20.0f, w.car ? 325.0f : 205.0f, w.car ? 270.0f : 75.0f};
        for (int v = 0; v < 3 && !out.empty(); ++v)
            for (const int width : {1920, 3840}) {
                if (width == 3840 && v) continue;
                const Canvas canvas{width, width * 9 / 16, 2};
                Picture p{canvas.width, canvas.height, {}};
                const auto t = Clock::now();
                painter.draw(viewpoint.camera(yaws[v], w.car ? 12.0f : 10.0f, 1.45f, canvas.width, canvas.height), canvas, 0x1F4FA8, crew, p.points, kNever);
                const double drawn = msSince(t);
                p.points = onStage(p);
                std::printf("  view %d, %d x %d: %.1f ms\n", v, canvas.width, canvas.height, drawn);
                writePng((out / (name + "-" + std::to_string(v) + "-" + std::to_string(canvas.height) + ".png")).wstring(), p);
            }
    }
    return vtest::finish("partstest");
}
