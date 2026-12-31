// The 3D module without the game: small archives made on the spot (made_files.h) go through every step from the file to the picture. No arguments.
#include "support/check.h"
#include "made_files.h"
#include "starts.h"
#include "times.h"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <random>

#include "assemble.h"
#include "draw.h"
#include "game_files.h"
#include "looks.h"
#include "memory.h"
#include "together.h"

using namespace studio;

namespace {

const Stop kNever = [] { return false; };
Helpers g_alone(0), g_crew(4);

std::string say(Vec3 v) { return "(" + std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z) + ")"; }
bool near3(Vec3 a, Vec3 b, float off = 0.001f) { return length(a - b) <= off; }

bool read(const made::Parts& p, Drawable& out, std::string& why, bool geometry = true) {
    return readDrawable(p.system.data(), p.system.size(), p.graphics.data(), p.graphics.size(), geometry, out, kNever, why);
}
Drawable drawable(const made::Model& m) {
    Drawable out;
    std::string why;
    check("a made model is read: " + m.name, read(made::layOut(m), out, why), why);
    return out;
}

// ------------------------------------------------------------------------------------------------ finding the files
void places() {
    using List = std::vector<std::wstring>;
    const List all = placesToLook({L"x.exe", L"run", L"C:\\three\\game_scarlett_master.exe", L"--game-dir", L"C:\\one\\", L"--GAME-DIR=C:/two", L"--game-dir"}, {L"D:\\four", L"", L"\\\\server\\share", L"\\\\?\\C:\\one"});
    check("--game-dir first, then the game's program, then what stands behind run, then the rest",
          all == List{L"C:\\one", L"C:\\two", L"C:\\three", L"C:\\three\\game_scarlett_master.exe", L"D:\\four"}, std::to_string(all.size()));
    check("the program's own name is no argument", placesToLook({L"C:\\a\\game_scarlett_master.exe"}, {}).empty());
    check("only drive letters", placesToLook({L"x", L"--game-dir", L"\\\\?\\UNC\\server\\share"}, {L"\\\\.\\pipe\\x"}).empty());
    check("this process has places", !placesOfThisProcess(nullptr).empty());

    const vtest::TempFolder t("vinco-places");
    const std::string mark("\x39\x46\x50\x52 archive", 12);
    t.put("game/levels.rpf", mark), t.put("game/data.rpf", mark), t.put("game/1/2/3/4/5/x.txt", ""), t.put("half/levels.rpf", mark);
    t.put("wrong/levels.rpf", mark), t.put("wrong/data.rpf", "something else");
    const auto at = [&](const char* p) { return (t.path() / p).make_preferred().wstring(); };
    check("the folder itself", findGameFolder({at("game")}) == at("game"));
    check("four folders above", findGameFolder({at("game/1/2/3/4")}) == at("game"));
    check("not five", findGameFolder({at("game/1/2/3/4/5")}).empty());
    check("a folder that is not there leads to the ones above", findGameFolder({at("game/not/there")}) == at("game"));
    check("one archive is not enough, wrong marks do not count, the next place does", findGameFolder({at("half"), at("wrong"), at("game/1")}) == at("game"));
    check("nothing found", findGameFolder({at("half")}).empty() && findGameFolder({}).empty());
}

void ids() {
    const VehicleRow vehicles[] = {{"akuma2", 0, -1, -1, -1}, {"bmx", 0, -1, -1, -1}, {"bmx_2", 0, -1, -1, -1}};
    const ItemRow items[] = {{0x0000BEEF, 0, 1}, {0xFFFFFFFE, 0, 1}};
    const Index index{nullptr, 0, vehicles, 3, items, 2, nullptr, 0};
    check("vehicles by name", findModel(index, L"cars/bmx") == 1 && findModel(index, L"cars/akuma2") == 0 && findModel(index, L"cars/bmx_2") == 2);
    check("capitals do not matter", findModel(index, L"Cars/BMX") == 1 && findModel(index, L"items/0000beef") == 3 && findModel(index, L"items/FFFFFFFE") == 4);
    int found = 0;
    for (const wchar_t* id : {L"", L"/", L"cars", L"cars/", L"cars/none", L"bmx", L"cars/bmx/", L"cars//bmx", L"cars/bmx ", L"cars/bm\u00d8", L"cars/bmx.", L"people/bmx", L"items/BEEF", L"items/0x00BEEF",
                               L"items/0000BEEFF", L"items/0000BEEG", L"items/00000001", L"cars/bmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmxbmx"})
        found += findModel(index, id) >= 0;
    check("anything else is no id", found == 0 && findModel(index, nullptr) == -1, std::to_string(found));
    check("numbers back to ids", idOf(index, 1) == "cars/bmx" && idOf(index, 3) == "items/0000BEEF" && idOf(index, 5).empty() && idOf(index, -1).empty() && modelCount(index) == 5);
}

// ------------------------------------------------------------------------------------------------ unpacking
void unpacking() {
    made::Game game;
    // a body large enough for structures in two streams and buffers in two: 65,536 bytes and a rest, then the graphics part
    made::Model big = made::vehicleBody("Big_hi");
    std::mt19937 dice(1);
    std::uniform_real_distribution<float> any(-1, 1);
    made::Geometry& g = big.geometries[0];
    while (g.at.size() < 60000) g.at.push_back({any(dice), any(dice), any(dice)}), g.normal.push_back({0, 0, 1}), g.part.push_back(1), g.bone.push_back(0);
    const made::Parts parts = made::layOut(big, 65536 + 5000), small = made::layOut(made::rim("small_hi"));
    const size_t s = parts.system.size(), all = s + parts.graphics.size();
    check("the made model is large enough", all - s > 1000000 && s > 65536);
    const std::vector<std::vector<size_t>> cuts = {{}, {65536}, {65536, s + 65536}};
    std::vector<int> rows;
    made::Parts onlySystem{parts.system, {}};
    rows.push_back(game.add(0, "big_hi", made::pack(onlySystem), onlySystem));
    for (const auto& c : cuts) rows.push_back(game.add(rows.size() % 2 ? 1 : 0, "big_hi", made::pack(parts, c), parts));
    const int good = game.add(1, "small_hi", made::pack(small), small);

    // the same small model, each with another fault
    const auto broken = [&](const char* name, const auto& hurt) {
        made::Bytes packed = made::pack(small);
        hurt(packed);
        return game.add(0, name, packed, small);
    };
    const int checksum = broken("small_hi", [](made::Bytes& b) { b.back() ^= 1; });
    const int content = broken("small_hi", [](made::Bytes& b) { b[b.size() / 2] ^= 0x40; });
    const int zeros = broken("small_hi", [](made::Bytes& b) { b[7] = 1; });
    const int block = broken("small_hi", [](made::Bytes& b) { b[18] |= 6; });
    const int second = broken("small_hi", [&](made::Bytes& b) { b[(16 + 2 + 5 + small.system.size() + 4 + 15) / 16 * 16] = 0; });
    const int name = broken("other_hi", [](made::Bytes&) {});
    const int cutOff = game.add(0, "small_hi", made::pack(small), small);
    game.row(cutOff).packed -= 40;
    const int tooLong = game.add(0, "small_hi", made::pack(small), small);
    game.row(tooLong).graphics -= 16;
    const int tooShort = game.add(0, "small_hi", made::pack(small), small);
    game.row(tooShort).graphics += 16;
    const int padding = game.add(0, "small_hi", made::pack(small), small);
    game.row(padding).packed += 16;
    const int beyond = game.add(1, "small_hi", made::pack(small), small);
    game.write();
    game.row(beyond).page += 1000;
    int empty = game.add(1, "small_hi", made::pack(small), small);
    game.row(empty).packed = 0;

    Archives archives;
    check("the made archives open", archives.open(game.folder().path().wstring()) && archives.isOpen());
    const Index index = game.index();
    const char* streams[4] = {"one stream", "two streams", "three streams, the structures in two", "four streams"};
    for (int i = 0; i < 4; ++i) {
        Bytes out;
        std::string why;
        const bool ok = readResource(archives, index.files[rows[static_cast<size_t>(i)]], out, kNever, why);
        const made::Parts& want = i ? parts : onlySystem;
        check(std::string("a chain of ") + streams[i], ok && out.system == want.system.size() && out.graphics == want.graphics.size() && std::memcmp(out.structures(), want.system.data(), want.system.size()) == 0 &&
              (want.graphics.empty() || std::memcmp(out.buffers(), want.graphics.data(), want.graphics.size()) == 0), why);
    }
    const auto refused = [&](const char* what, int row, const char* reason) {
        Bytes out;
        std::string why;
        check(std::string("refused: ") + what, !readResource(archives, index.files[row], out, kNever, why) && why == reason, why);
    };
    Bytes out;
    std::string why;
    check("the small one is good", readResource(archives, index.files[good], out, kNever, why), why);
    refused("a wrong checksum", checksum, "wrong checksum");
    refused("a changed byte", content, "wrong checksum");
    refused("no zeros in front", zeros, "no model begins at its place");
    refused("a block of no known kind", block, "damaged data");
    refused("the second stream is not there", second, "a part of it is missing");
    refused("another model at its place", name, "another model lies at its place");
    refused("cut short", cutOff, "a stream ends too early");
    refused("more than the index says", tooLong, "longer than the index says");
    refused("less than the index says", tooShort, "a part of it is missing");
    refused("bytes behind the last stream", padding, "shorter than the index says");
    refused("behind the end of the file", beyond, "the file ends too early");
    refused("an empty row", empty, "nothing in the index");
    int asked = 0;
    check("stop ends it without a reason", !readResource(archives, index.files[rows[1]], out, [&] { return ++asked > 3; }, why) && why.empty() && asked == 4, why);

    // the probe: eight places, four in each archive
    check("other files do not fit", !filesFit(archives, index));
    const Index fits{index.files, 5, nullptr, 0, nullptr, 0, nullptr, 0};
    check("the right files fit", filesFit(archives, fits));
    archives.close();
    check("closed is closed", !archives.isOpen() && !filesFit(archives, fits));
}

// ------------------------------------------------------------------------------------------------ geometry
void geometry() {
    std::mt19937 dice(2);
    std::uniform_real_distribution<float> any(-1, 1);
    std::vector<Vec3> points, normals;
    for (int i = 0; i < 300; ++i) points.push_back({any(dice) * 1.1f + 3, any(dice) * 2.7f, any(dice) * 0.6f - 1}), normals.push_back(unit({any(dice), any(dice), any(dice)}));
    const char* forms[4] = {"floats", "packed, axis order 0", "packed, axis order 1", "packed, axis order 2"};
    for (int f = 0; f < 4; ++f) {
        made::Model m;
        m.name = "points_hi";
        made::Geometry g;
        g.at = points, g.normal = normals, g.index = {0, 1, 2, 297, 298, 299}, g.places = static_cast<made::Places>(f), g.shader = 0x12345678 + static_cast<uint32_t>(f);
        for (int i = 0; i < 300; ++i) g.part.push_back(static_cast<uint8_t>(i)), g.bone.push_back(static_cast<uint32_t>(i % 200));
        m.geometries.push_back(g);
        m.least = {1, 2, 3}, m.most = {4, 5, 6};
        const Drawable d = drawable(m);
        float place = 0, turn = 0;
        bool rest = d.geometries.size() == 1 && d.geometries[0].at.size() == 300;
        for (size_t i = 0; rest && i < 300; ++i) {
            place = std::max(place, length(d.geometries[0].at[i] - points[i]));
            turn = std::max(turn, length(d.geometries[0].normal[i] - normals[i]));
            rest = d.geometries[0].part[i] == static_cast<uint8_t>(i) && d.geometries[0].bone[i] == i % 200;
        }
        check(std::string("places, normals (folded ones too), part and bone numbers: ") + forms[f], rest && place < 0.0001f && turn < 0.006f, std::to_string(place) + " " + std::to_string(turn));
        check("triangles, shader and stated box", rest && d.geometries[0].index == g.index && d.geometries[0].shader == g.shader && near3(d.least, {1, 2, 3}) && near3(d.most, {4, 5, 6}));
    }
    const std::pair<made::BoneNumbers, const char*> numbers[] = {{made::BoneNumbers::oneByte, "one byte"}, {made::BoneNumbers::oneWord, "two bytes"}, {made::BoneNumbers::fourBytes, "four of one byte"},
                                                                {made::BoneNumbers::fourWords, "four of two bytes"}, {made::BoneNumbers::fourLong, "four of four bytes"}};
    for (const auto& [form, text] : numbers) {
        made::Model m;
        m.name = "bones_hi";
        m.geometries.push_back(made::box({0, 0, 0}, {1, 1, 1}));
        m.geometries[0].numbers = form;
        const uint32_t bone = form == made::BoneNumbers::oneByte || form == made::BoneNumbers::fourBytes ? 201 : 1201;
        m.geometries[0].bone.assign(24, bone);
        const Drawable d = drawable(m);
        check(std::string("bone numbers: ") + text + ", the heaviest counts", d.geometries.size() == 1 && d.geometries[0].bone[5] == bone);
    }
    {
        made::Model m;
        m.name = "without_hi";
        for (int i = 0; i < 4; ++i) m.geometries.push_back(made::box({0, 0, 0}, {1, 1, 1}, static_cast<uint8_t>(i)));
        m.geometries[0].places = made::Places::unknownForm, m.geometries[1].places = made::Places::unknownOrder;
        m.geometries[2].numbers = made::BoneNumbers::none, m.geometries[2].normal.clear();
        const Drawable d = drawable(m);
        check("a geometry with an unknown packing is left out, the others stay", d.geometries.size() == 2 && d.geometries[0].part[0] == 2 && d.geometries[1].part[0] == 3);
        check("no bone and no normal", d.geometries[0].bone[0] == kNoBone && length(d.geometries[0].normal[0]) == 0);
        m.geometries.clear();
        check("a model without triangles is no fault", drawable(m).geometries.empty());
    }
    {   // more than 65,536 references: the number of a group's first one has only 16 bits
        made::Model m;
        m.name = "grid_hi";
        made::Geometry g;
        for (int y = 0; y < 200; ++y)
            for (int x = 0; x < 200; ++x) g.at.push_back({x * 0.01f, y * 0.01f, 0}), g.normal.push_back({0, 0, 1});
        for (uint32_t y = 0; y < 199; ++y)
            for (uint32_t x = 0; x < 199; ++x)
                for (const uint32_t i : {0u, 1u, 200u, 1u, 201u, 200u}) g.index.push_back(y * 200 + x + i);
        m.geometries.push_back(g);
        const Drawable d = drawable(m);
        check("237,606 references: the short numbers run over three times", d.geometries.size() == 1 && d.geometries[0].index == g.index, std::to_string(g.index.size()));
    }
    {   // bones
        made::Model m = made::vehicleBody();
        m.bones[3].place = made::turnZ(10, {4, 5, 6});
        m.bones[3].place = chain(m.bones[3].place, Frame{{1, 0, 0, 0, 0, -1, 0, 1, 0}, {}});
        const Drawable d = drawable(m);
        const Frame &a = d.bones[3].place, &b = m.bones[3].place;
        check("bones: name in small letters, parent, place, turn the right way round", d.bones.size() == 7 && d.bones[1].name == "wheel_lf" && d.bones[1].parent == 0 && near3(a.at, b.at) &&
              near3(turned(a, {1, 2, 3}), turned(b, {1, 2, 3})), say(a.at));
        check("discs, and nothing else from the collision data", d.discs.size() == 8 && d.discs[1].radius == 0.35f && d.discs[1].half == 0.12f && near3(d.discs[1].centre, {-1.05f, 1.3f, -0.4f}));
        Drawable bones;
        std::string why;
        check("only bones and discs when asked", read(made::layOut(m), bones, why, false) && bones.geometries.empty() && bones.bones.size() == 7 && bones.discs.size() == 8);
    }

    // what does not fit is refused with a reason
    const auto refused = [&](const char* what, const char* reason, const auto& hurt) {
        made::Model m = made::vehicleBody();
        m.geometries[0].places = made::Places::floats;
        made::Parts p = made::layOut(m);
        hurt(p);
        Drawable d;
        std::string why;
        check(std::string("refused: ") + what, !read(p, d, why) && why == reason && d.geometries.empty() && d.bones.empty(), why);
    };
    const uint64_t base = 0x100;  // where made_files puts the drawable of a fragment
    const auto at = [](const made::Bytes& b, uint64_t place) { uint64_t v; std::memcpy(&v, b.data() + place, 8); return v & 0x0FFFFFFF; };
    const auto geometryAt = [&](const made::Parts& p) { return at(p.system, at(p.system, at(p.system, at(p.system, at(p.system, base + 0x50))) + 8)); };
    refused("empty structures", "something points outside of the file", [](made::Parts& p) { p.system.clear(); });
    refused("no drawable", "no model in it", [&](made::Parts& p) { made::set<uint64_t>(p.system, base + 0x50, 0); });
    refused("a radius that cannot be", "no model in it", [&](made::Parts& p) { made::set(p.system, base + 0x2C, 1e9f); });
    refused("a pointer into nowhere", "something points outside of the file", [&](made::Parts& p) { made::set<uint64_t>(p.system, geometryAt(p) + 8, 0x51000000); });
    refused("buffers cut off", "something points outside of the file", [](made::Parts& p) { p.graphics.resize(p.graphics.size() / 2); });
    refused("a place that is no number", "a number that cannot be", [&](made::Parts& p) { made::set(p.graphics, 0x80, std::nanf("")); });
    refused("a place on the moon", "a number that cannot be", [&](made::Parts& p) { made::set(p.graphics, 0x80, 4e8f); });
    const auto triangles = [&](const made::Parts& p) { return at(p.system, at(p.system, at(p.system, geometryAt(p) + 0x40)) + 0x18); };
    refused("a reference to a vertex that is not there", "a triangle without its vertex", [&](made::Parts& p) { made::set<uint16_t>(p.graphics, triangles(p) + 12 + 16 + 12 * 4, 24); });
    refused("a triangle in a group that is not there", "a triangle without a group", [&](made::Parts& p) { made::set<uint32_t>(p.graphics, triangles(p) + 12 + 16, 1u << 21); });
    refused("a triangle outside of its group", "a triangle outside of its group", [&](made::Parts& p) { made::set<uint32_t>(p.graphics, triangles(p) + 12 + 16, 127); });
    refused("too many triangles", "too many triangles", [&](made::Parts& p) { made::set<uint32_t>(p.graphics, triangles(p) + 4, 2'000'001); });
    refused("too many vertices", "too many vertices", [&](made::Parts& p) { made::set<uint32_t>(p.system, at(p.system, at(p.system, geometryAt(p) + 8) + 0x40) + 0x138, 1'000'001u << 10); });
    refused("too many bones", "too many bones", [&](made::Parts& p) { made::set<uint16_t>(p.system, at(p.system, base + 0x18) + 0x6C, 4097); });
    refused("a wheel without a size", "a wheel that cannot be", [&](made::Parts& p) { made::set(p.system, at(p.system, at(p.system, at(p.system, at(p.system, 0x10) + 0x20) + 0x70)) + 0x14, std::nanf("")); });
    Drawable d;
    std::string why;
    const made::Parts p = made::layOut(made::vehicleBody());
    check("stop ends the reading without a reason", !readDrawable(p.system.data(), p.system.size(), p.graphics.data(), p.graphics.size(), true, d, [] { return true; }, why) && why.empty() && d.bones.empty());
}

// ------------------------------------------------------------------------------------------------ assembling
struct Extent { Vec3 least{1e9f, 1e9f, 1e9f}, most{-1e9f, -1e9f, -1e9f}; };
Extent extent(const Assembled& a, size_t placed) {  // the box of one placed geometry
    Extent e;
    for (const Vec3 v : a.geometries[a.placed[placed].geometry].at) {
        const Vec3 p = apply(a.placed[placed].frame, v);
        e.least = lesser(e.least, p), e.most = greater(e.most, p);
    }
    return e;
}

void vehicles() {
    Drawable rim = drawable(made::rim()), tyre = drawable(made::tyre());
    const Assembled a = assembleVehicle(drawable(made::vehicleBody()), nullptr, &rim, &tyre);
    check("a body and four wheels; bones with similar names get none", a.wheels == 4 && a.parts == 0 && a.placed.size() == 1 + 4 * 3, std::to_string(a.wheels));
    // per wheel: rim, cap, tyre. Radius 0.35 of 0.7 and half width 0.12 of 0.24: everything half as large
    const Extent cap = extent(a, 2), left = extent(a, 3), right = extent(a, 6), rightCap = extent(a, 5);
    check("size and place of a wheel by the disc of the hub, not by the brake's", near3(left.least, {-1.15f, 0.95f, -0.75f}) && near3(left.most, {-0.95f, 1.65f, -0.05f}), say(left.least) + say(left.most));
    check("the same on the right", near3(right.least, {0.95f, 0.95f, -0.75f}) && near3(right.most, {1.15f, 1.65f, -0.05f}), say(right.least) + say(right.most));
    check("caps look outwards on both sides", cap.least.x < -1.16f && rightCap.most.x > 1.16f, say(cap.least) + say(rightCap.most));
    check("the box goes round everything", near3(a.least, {-1.17f, -2, -0.75f}) && near3(a.most, {1.17f, 2, 0.5f}), say(a.least) + say(a.most));
    check("looks: rim and tyre", a.look[1][0] == kRim && a.look[3][0] == kTyre && a.look[0].size() == 12);

    Drawable tyreOnly = drawable(made::tyre());
    made::Model bike = made::vehicleBody("bike_hi");
    bike.bones.resize(3), bike.discs.resize(4);
    for (int i = 0; i < 2; ++i) bike.bones[static_cast<size_t>(i) + 1].place = made::at(0.02f, i ? -1.0f : 1.0f, 0), bike.discs[static_cast<size_t>(i) * 2 + 1].centre = {0.02f, i ? -1.0f : 1.0f, 0};
    rim = drawable(made::rim());
    const Assembled b = assembleVehicle(drawable(bike), nullptr, &rim, &tyreOnly);
    check("a motorbike's wheels are not turned round", b.wheels == 2 && extent(b, 2).least.x < -0.09f && extent(b, 5).least.x < -0.09f);

    made::Model rail = made::vehicleBody("rail_hi");
    rail.discs.resize(6);
    rim = drawable(made::rim());
    const Assembled c = assembleVehicle(drawable(rail), nullptr, &rim, nullptr);
    check("without a disc no wheel; without a tyre the rim has the measures 0.5 and 0.25", c.wheels == 3 && std::fabs(extent(c, 1).most.z - extent(c, 1).least.z - 0.7f) < 0.001f, std::to_string(c.wheels));
    check("without rim and tyre no wheels at all", assembleVehicle(drawable(made::vehicleBody()), nullptr, nullptr, nullptr).wheels == 0);

    made::Model pickup = made::vehicleBody("pickup_hi"), bed;
    pickup.bones.push_back({"mod_bed_attach", 0, made::turnZ(90, {0, -1, 0.5f})});
    bed.name = "pickup_pickup_hi", bed.geometries.push_back(made::box({0, 0, 0}, {1, 0.5f, 0.25f}));
    Drawable bedRead = drawable(bed);
    const Assembled d = assembleVehicle(drawable(pickup), &bedRead, nullptr, nullptr);
    check("the bed hangs on its bone, turned like it", near3(extent(d, 1).least, {-0.5f, -1, 0.5f}) && near3(extent(d, 1).most, {0, 0, 0.75f}), say(extent(d, 1).least));
    bedRead = drawable(bed);
    check("without the bone it stays where it is", near3(extent(assembleVehicle(drawable(made::vehicleBody()), &bedRead, nullptr, nullptr), 1).most, {1, 0.5f, 0.25f}));
}

// What the owner changed: parts on bones, what they hide, wheels of another kind behind.
void changes() {
    made::Model body = made::vehicleBody();
    body.bones.push_back({"bumper_f", 0, made::turnZ(90, {0, 2, 0})});
    made::addBox(body.geometries[0], {-1, 2, -0.2f}, {1, 2.2f, 0.2f}, 0, 7);
    Drawable rim = drawable(made::rim()), tyre = drawable(made::tyre());
    check("the hash of a bone", boneHash("wheel_lf") == boneHash("Wheel_LF") && boneHash("optic") == 0x1301CC6F);
    const Assembled stock = assembleVehicle(drawable(body), nullptr, &rim, &tyre);
    made::Model spoiler;
    spoiler.name = "spoiler_hi", spoiler.geometries.push_back(made::box({0, 0, 0}, {1, 0.1f, 0.1f}));
    const Drawable wing = drawable(spoiler);
    Changes c;
    c.parts = {{&wing, boneHash("bumper_f")}, {&wing, 0}, {&wing, 0x12345678}};
    c.hidden = {boneHash("bumper_f"), boneHash("wheel_rf")};
    c.rimColour = 0xF0AA5500;
    rim = drawable(made::rim()), tyre = drawable(made::tyre());  // the first car has taken the others
    Drawable small = drawable(made::rim("small_hi")), fat = drawable(made::tyre("fat_hi"));
    fat.most.y = 1.4f;  // twice as large: on the same disc it is drawn half as large
    c.rimRear = &small, c.tyreRear = &fat;
    const Assembled a = assembleVehicle(drawable(body), nullptr, &rim, &tyre, {}, &c);
    check("parts on their bones and in the middle; one whose bone is not there is left out", a.parts == 2, std::to_string(a.parts));
    check("turned like the bone", near3(extent(a, 1).least, {-0.1f, 2, 0}) && near3(extent(a, 1).most, {0, 3, 0.1f}), say(extent(a, 1).least));
    check("no bone: the middle of the model", near3(extent(a, 2).most, {1, 0.1f, 0.1f}));
    check("what the body has there is gone, the rest stays", std::count(a.look[0].begin(), a.look[0].end(), kGone) == 12 && a.look[0].size() == 24 && std::count(stock.look[0].begin(), stock.look[0].end(), kGone) == 0);
    check("a hidden hub has no wheel", a.wheels == 3 && stock.wheels == 4, std::to_string(a.wheels));
    const Extent front = extent(a, 5), rear = extent(a, 8);
    check("other wheels behind than in front", std::fabs(front.most.z - front.least.z - 0.7f) < 0.001f && std::fabs(rear.most.z - rear.least.z - 0.35f) < 0.001f, say(front.most - front.least) + say(rear.most - rear.least));
    check("the rims in their colour", a.own.size() == 1 && a.own[0].colour == 0xAA5500 && a.look[3][0] == kLookCount && a.look[5][0] == kTyre);
    Changes none;
    rim = drawable(made::rim()), tyre = drawable(made::tyre());
    const Assembled same = assembleVehicle(drawable(body), nullptr, &rim, &tyre, {}, &none);
    check("no change: as it leaves the shop", same.placed.size() == stock.placed.size() && same.wheels == 4 && same.own.empty() && near3(same.most, stock.most));
}

made::Model part(const char* name, std::vector<Bone> bones, std::vector<made::Geometry> boxes) {
    made::Model m;
    m.name = name, m.bones = std::move(bones), m.geometries = std::move(boxes);
    return m;
}

// Root with a crude cube, a receiver with a barrel along +x, and a small knob on its right side near the muzzle. The knob's socket is turned by 10 degrees.
std::vector<ItemPart> madeWeapon() {
    const Frame plug = made::turnZ(-25, {0.3f, 0.1f, 0});
    std::vector<ItemPart> parts;
    parts.push_back({drawable(part("w_hi", {{"root", -1, {}}, {"WAP_receiver", 0, made::at(0, 0, 0.1f)}}, {made::box({-3, -3, -3}, {3, 3, 3})})), 3});
    parts.push_back({drawable(part("w_receiver_hi", {{"aap_nothing", -1, made::at(5, 5, 5)}, {"aap_receiver", -1, made::at(0, 0, 0.1f)}, {"wap_knob", 1, made::turnZ(10, {0.35f, -0.03f, -0.02f})}, {"wap_receiver", 1, made::at(9, 9, 9)}},
                                   {made::box({-0.4f, -0.03f, -0.05f}, {0.5f, 0.03f, 0.05f})})), 3});
    made::Geometry knob;
    knob.places = made::Places::floats;
    for (const Vec3 v : {Vec3{0, 0, 0}, Vec3{0.05f, 0, 0}, Vec3{0, -0.04f, 0}, Vec3{0, 0, 0.04f}}) knob.at.push_back(apply(plug, v));
    knob.index = {0, 1, 2, 0, 2, 3, 0, 3, 1, 1, 2, 3};
    parts.push_back({drawable(part("w_knob_hi", {{"aap_knob", -1, plug}}, {knob})), 2});
    return parts;
}

void items() {
    std::vector<ItemPart> parts = madeWeapon();
    parts.push_back({drawable(part("w_lost_hi", {{"aap_elsewhere", -1, {}}}, {made::box({-9, -9, -9}, {9, 9, 9})})), 1});
    const Assembled a = assembleItem(parts);
    check("root, receiver and knob; the part without a socket is left out, the root's crude cube is not drawn", a.parts == 3 && a.placed.size() == 2 && a.geometries.size() == 2, std::to_string(a.parts));
    const Frame socket = made::turnZ(10, {0.35f, -0.03f, -0.02f});
    const Vec3 knob[4] = {{0, 0, 0}, {0.05f, 0, 0}, {0, -0.04f, 0}, {0, 0, 0.04f}};
    float off = 0;
    for (size_t i = 0; i < 4; ++i) off = std::max(off, length(apply(a.placed[1].frame, a.geometries[1].at[i]) - apply(socket, knob[i])));
    check("the turned socket: corners within 1 mm (catches a matrix that is read the wrong way round)", off < 0.001f, std::to_string(off));
    check("the first socket of a name counts", near3(extent(a, 0).least, {-0.4f, -0.03f, -0.05f}), say(extent(a, 0).least));
    check("tones become looks", a.look[0][0] == kItemDark && a.look[1][0] == kItemBright);

    // in any order, and with the colours of a finish by the zones of the points
    std::vector<ItemPart> turned = madeWeapon();
    std::swap(turned[1], turned[2]);  // the knob before the receiver that has its socket
    const uint32_t zones[8] = {0xF0112233, 0x0F445566, 0xF0112233, 0xF0112233, 0xF0112233, 0xF0112233, 0xF0112233, 0xF0112233};
    std::copy_n(zones, 8, turned[1].zone);
    turned[1].drawable.geometries[0].zone.assign(4, 1);
    turned[1].drawable.geometries[0].zone[0] = 0;
    check("and the picture knows that something is missing", a.loose);
    const Assembled other = assembleItem(turned);
    check("a part that waits for its socket", other.parts == 3 && other.placed.size() == 2);
    const size_t knobAt = other.geometries[0].at.size() == 4 ? 0 : 1;
    check("two colours of a finish, each once, by the first corner of the triangle", other.own.size() == 2 && other.own[0].colour == 0x112233 && other.own[0].gloss == 1 && other.own[0].metal == 0 && other.own[1].metal == 1 &&
          other.look[knobAt][0] == kLookCount && other.look[knobAt][3] == kLookCount + 1 && other.look[1 - knobAt][0] == kItemDark, std::to_string(other.own.size()));

    // the game says for some parts which bone they sit on: another name than their plug's, or a part without a plug
    const auto on = [&](const char* bone, std::vector<Bone> bones) {
        const Frame there = made::turnZ(90, {1, 2, 3});
        return assembleItem({{drawable(part("r_hi", {{"wap_body", -1, there}, {"wpn_loc_ammo_01", -1, made::at(0, 0, 1)}, {"wap_scope", -1, made::at(5, 5, 5)}}, {})), 0},
                             {drawable(part("p_hi", std::move(bones), {made::box({0, 0, 0}, {1, 0.5f, 0.5f})})), 0, {}, bone ? boneHash(bone) : 0}});
    };
    const auto low = [](const Assembled& a) { return a.placed.empty() ? Vec3{99, 99, 99} : apply(a.placed[0].frame, {0, 0, 0}); };
    check("on the bone the game names, not on that of its plug", near3(low(on("wap_body", {{"aap_scope", -1, made::at(0, 0, 0)}})), {1, 2, 3}), say(low(on("wap_body", {{"aap_scope", -1, made::at(0, 0, 0)}}))));
    check("by its plug", near3(low(on("wap_body", {{"aap_scope", -1, made::at(1, 0, 0)}})), {1, 1, 3}));
    check("without a plug by its own middle", near3(low(on("wpn_loc_ammo_01", {})), {0, 0, 1}));
    check("a bone that is nowhere: by the name of the plug", near3(low(on("wap_nothing", {{"aap_scope", -1, made::at(0, 0, 0)}})), {5, 5, 5}));
    check("neither: left out, and that is no fault", on(nullptr, {}).parts == 1 && !on(nullptr, {}).loose);

    parts.erase(parts.begin() + 1, parts.end());
    const Assembled root = assembleItem(std::move(parts));
    check("a root alone misses nothing", !root.loose);
    check("a root alone is drawn", root.parts == 1 && root.placed.size() == 1 && root.geometries.size() == 1);
    check("nothing at all is no fault", assembleItem({}).placed.empty());

    // laying down: three different sizes in every order of the axes. Afterwards the longest lies along x, and no arrangement is a mirror
    const auto lay = [](Vec3 size) { return assembleItem({{drawable(part("box_hi", {}, {made::box({0, 0, 0}, size)})), 0}}); };
    struct Case { Vec3 in, out; Vec3 right, depth, up; };
    const Case cases[] = {
        {{0.9f, 0.1f, 0.3f}, {0.9f, 0.1f, 0.3f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},    // lies right already
        {{0.9f, 0.3f, 0.1f}, {0.9f, 0.1f, 0.3f}, {1, 0, 0}, {0, 0, -1}, {0, 1, 0}},   // z is thin: it goes into the depth
        {{0.1f, 0.9f, 0.3f}, {0.9f, 0.1f, 0.3f}, {0, 1, 0}, {-1, 0, 0}, {0, 0, 1}},   // y is long
        {{0.3f, 0.9f, 0.1f}, {0.9f, 0.1f, 0.3f}, {0, 1, 0}, {0, 0, 1}, {1, 0, 0}},    // y long, z thin
        {{0.3f, 0.1f, 0.9f}, {0.9f, 0.1f, 0.3f}, {0, 0, 1}, {0, 1, 0}, {-1, 0, 0}},   // z long, x becomes up: turned round
        {{0.1f, 0.3f, 0.9f}, {0.9f, 0.1f, 0.3f}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}},    // z long, x thin
        {{0.9f, 1.0f, 0.9f}, {0.9f, 1.0f, 0.9f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},    // hardly longer is not longer
        {{1.0f, 0.2f, 1.14f}, {1.0f, 0.2f, 1.14f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  // 15 % is where it begins
        {{1.0f, 0.2f, 1.16f}, {1.16f, 0.2f, 1.0f}, {0, 0, 1}, {0, 1, 0}, {-1, 0, 0}},
        {{1.0f, 0.3f, 0.19f}, {1.0f, 0.3f, 0.19f}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  // and 60 % for what is thin
        {{1.0f, 0.3f, 0.17f}, {1.0f, 0.17f, 0.3f}, {1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
    };
    for (const Case& c : cases) {
        const Assembled l = lay(c.in);
        const Frame& f = l.placed[0].frame;
        const Vec3 rows[3] = {{f.turn[0], f.turn[1], f.turn[2]}, {f.turn[3], f.turn[4], f.turn[5]}, {f.turn[6], f.turn[7], f.turn[8]}};
        check("laid down: " + say(c.in), near3(l.most - l.least, c.out) && near3(rows[0], c.right) && near3(rows[1], c.depth) && near3(rows[2], c.up) && dot(cross(rows[0], rows[1]), rows[2]) > 0.99f,
              say(rows[0]) + say(rows[1]) + say(rows[2]));
    }
    // several parts: only when it stands upright
    const auto pair = [](Vec3 size) {
        return assembleItem({{drawable(part("p_hi", {{"wap_body", -1, {}}}, {})), 0}, {drawable(part("p_body_hi", {{"aap_body", -1, {}}}, {made::box({0, 0, 0}, size)})), 0}});
    };
    check("a weapon of several parts stays as it is", near3(pair({0.2f, 0.5f, 0.6f}).most, {0.2f, 0.5f, 0.6f}));
    const Assembled up = pair({0.1f, 0.3f, 0.9f});
    check("unless it stands upright", near3(up.most - up.least, {0.9f, 0.1f, 0.3f}), say(up.most - up.least));
}

// ------------------------------------------------------------------------------------------------ looks
void looks() {
    std::vector<Bone> bones;
    for (const char* name : {"bodyshell", "taillight_l", "brakelight_m", "indicator_rf", "headlight_l", "window_lf", "windscreen", "softtop_1", "roof", "guard"}) bones.push_back({name, -1, {}});
    const auto one = [&](uint32_t shader, int partNumber, uint16_t bone, bool guards = false) {
        Geometry g;
        g.shader = shader, g.at.resize(3), g.part = {static_cast<uint8_t>(partNumber), 0, 0}, g.bone = {bone, 0, 0}, g.index = {0, 1, 2};
        return static_cast<int>(bodyLooks(g, bones, guards)[0]);
    };
    bool glass = true;
    for (const uint32_t shader : {0xBD71BDBFu, 0xFA9CC069u, 0x4917C9A9u, 0x886E660Cu, 0x4DC0AC6Au}) glass = glass && one(shader, 0, 0) == kWindow;
    check("five shaders are windows", glass);
    constexpr uint32_t lens = 0x389206D1;
    check("lamps by their bones", one(lens, 0, 1) == kLampRed && one(lens, 0, 2) == kLampRed && one(lens, 0, 3) == kLampAmber && one(lens, 0, 4) == kLampClear && one(lens, 0, 0) == kLampClear);
    check("windows with the lamp shader", one(lens, 0, 5) == kWindow && one(lens, 0, 6) == kWindow && one(lens, 0, 7) == kWindow && one(lens, 0, 8) == kWindow);
    check("guards of that material are plastic, real lamps stay", one(lens, 0, 9, true) == kPlastic && one(lens, 0, 4, true) == kLampClear && one(lens, 0, 5, true) == kWindow);
    check("a bone that is not there", one(lens, 0, 77) == kLampClear && one(lens, 0, kNoBone) == kLampClear);
    check("chrome, bright metal, black, floor, inside", one(0x03B27476, 0, 0) == kChrome && one(0x29648098, 0, 0) == kBrightMetal && one(0x5A693BBE, 0, 0) == kBrightMetal && one(0x4D2B05E7, 0, 0) == kBlack &&
          one(0xFC34F08B, 0, 0) == kFloor && one(0x11111111, 0, 0) == kInside);
    int count[kLookCount] = {};
    for (int i = 0; i < 256; ++i) {
        const int a = one(0x4AA38282, i, 0), b = one(0x476AC73A, i, 0);
        if (a == b) ++count[a];
    }
    check("part numbers: 46 painted, 23 metal, a mirror, 2 grille, the rest plastic", count[kPaint] == 46 && count[kMetal] == 23 && count[kMirror] == 1 && count[kGrille] == 2 && count[kPlastic] == 184,
          std::to_string(count[kPaint]) + " " + std::to_string(count[kMetal]) + " " + std::to_string(count[kPlastic]));
    check("some of them by hand", one(0x4AA38282, 5, 0) == kPaint && one(0x4AA38282, 6, 0) == kPlastic && one(0x4AA38282, 132, 0) == kPaint && one(0x4AA38282, 34, 0) == kMirror && one(0x4AA38282, 95, 0) == kGrille);

    made::Model drone = made::vehicleBody("drone_hi");
    drone.bones = {{"chassis", -1, {}}, {"headlight_l", 0, {}}};
    drone.geometries = {made::box({-1, -1, -1}, {1, 1, 1}), made::box({-2, -2, -2}, {2, 2, 2})};
    drone.geometries[1].shader = lens;
    const Drawable guarded = drawable(drone);
    drone.geometries[1].bone.assign(24, 1);
    check("half of all triangles are lenses without a lamp: guards", lensesAreGuards(guarded) && !lensesAreGuards(drawable(drone)));
    check("the four tones of the index", surface(kItemPlain).colour == 0x8A9098 && surface(kItemPlastic).colour == 0x44484E && surface(kItemBright).colour == 0x8B9098 && surface(kItemDark).colour == 0x5A5F66);
}

// ------------------------------------------------------------------------------------------------ pictures
int red(uint32_t p) { return static_cast<int>(p >> 16 & 255); }

void pictures() {
    Drawable rim = drawable(made::rim()), tyre = drawable(made::tyre());
    const Assembled cart = assembleVehicle(drawable(made::vehicleBody()), nullptr, &rim, &tyre);
    Painter painter(cart);
    check("every wheel's triangles count", painter.triangles() == 12 + 4 * 36, std::to_string(painter.triangles()));
    Viewpoint viewpoint(cart.least, cart.most);
    const Canvas canvas;
    std::vector<uint32_t> one, five;
    const Camera camera = viewpoint.camera(145, 12, 1.45f, 800, 440);
    painter.draw(camera, canvas, 0xB42238, g_alone, one, kNever);
    painter.draw(camera, canvas, 0xB42238, g_crew, five, kNever);
    check("the same bytes with one and with five threads", one.size() == 800 * 440 && one == five);
    size_t covered = 0;
    bool multiplied = true;
    for (const uint32_t p : one) {
        const uint32_t a = p >> 24;
        covered += a > 0;
        multiplied = multiplied && (p >> 16 & 255) <= a && (p >> 8 & 255) <= a && (p & 255) <= a;
    }
    check("something is there, and no colour is above its alpha", covered > 20000 && covered < 300000 && multiplied, std::to_string(covered));
    int asked = 0;
    check("stop ends the drawing", !painter.draw(camera, canvas, 0, g_crew, one, [&] { return ++asked > 1; }));
    painter.draw(camera, {1600, 880, 2}, 0xB42238, g_crew, one, kNever);
    check("a fine picture is twice as large", one.size() == 1600 * 880);

    bool inside = true;
    size_t touched = 0;
    for (int yaw = 0; yaw < 360; yaw += 15)
        for (const float elevation : {-85.0f, 0.0f, 12.0f, 85.0f}) {
            painter.draw(viewpoint.camera(static_cast<float>(yaw), elevation, 1.45f, 800, 440), {800, 440, 1}, 0xFFFFFF, g_crew, one, kNever);
            for (size_t i = 0; i < 800; ++i) inside = inside && !(one[i] >> 24) && !(one[439 * 800 + i] >> 24);
            for (size_t i = 0; i < 440; ++i) inside = inside && !(one[i * 800] >> 24) && !(one[i * 800 + 799] >> 24);
            for (const uint32_t p : one) touched += p >> 24 != 0;
        }
    check("the resting size cuts nothing off at any yaw", inside && touched > 96 * 20000, std::to_string(touched / 96));
    const auto distance = [&](float yaw, float zoom) { return length(viewpoint.camera(yaw, 12, zoom, 800, 440).eye - (cart.least + cart.most) * 0.5f); };
    check("nothing pumps while it turns, and zoom brings it nearer", std::fabs(distance(0, 1.45f) - distance(77, 1.45f)) < 0.001f && std::fabs(distance(0, 0.725f) - 2 * distance(0, 1.45f)) < 0.01f && distance(0, 3) < distance(0, 1.45f));

    // directions: a marked box per side
    const auto look = [](float yaw, float elevation) { return cameraAt({}, yaw, elevation, 10, 3.7f); };
    const auto on = [](const Camera& c, Vec3 p) { return Vec3{dot(p - c.eye, c.right), dot(p - c.eye, c.up), dot(p - c.eye, c.forward)}; };
    const Vec3 nose{0, 1, 0}, top{0, 0, 1};
    check("yaw 0 from behind", on(look(0, 0), nose).z > 10.9f);
    check("yaw 90 nose to the left", on(look(90, 0), nose).x < -0.99f);
    check("yaw 180 nose towards you", on(look(180, 0), nose).z < 9.1f);
    check("yaw 270 nose to the right", on(look(270, 0), nose).x > 0.99f);
    check("elevation above 0 from above", on(look(30, 40), top).z < 9.5f && on(look(30, 40), top).y > 0);

    // the weapon: its muzzle points right at yaw 0, and the knob on its right side is in front
    const Assembled weapon = assembleItem(madeWeapon());
    Painter gun(weapon);
    Viewpoint at(weapon.least, weapon.most);
    const auto knobs = [&](float yaw) {  // points brighter than anything of the dark receiver around, by their half of the picture
        gun.draw(at.camera(yaw, 0, 1.45f, 800, 440), canvas, 0, g_crew, one, kNever);
        std::vector<int> row;
        std::pair<int, int> n{0, 0};
        Assembled dark = weapon;
        for (auto& l : dark.look) std::fill(l.begin(), l.end(), static_cast<uint8_t>(kItemDark));
        Painter plain(dark);
        plain.draw(at.camera(yaw, 0, 1.45f, 800, 440), canvas, 0, g_crew, five, kNever);
        for (size_t i = 0; i < one.size(); ++i)
            if (one[i] != five[i]) ++(i % 800 < 400 ? n.first : n.second);
        return n;
    };
    const auto front = knobs(0), behind = knobs(180);
    check("yaw 0: the knob is in front, near the muzzle on the right (catches a mirror)", front.second > 100 && front.first == 0, std::to_string(front.first) + " " + std::to_string(front.second));
    check("yaw 180: it is hidden behind", behind.first + behind.second < 10, std::to_string(behind.first + behind.second));

    // depth: one large sheet 6 mm above a deck of 12 m made of small plates, seen at a flat angle; nothing of the deck may come through
    made::Model deck = made::vehicleBody("deck_hi");
    deck.bones.clear(), deck.discs.clear();
    deck.geometries = {made::Geometry(), made::box({-1.4f, -5.9f, 0.005f}, {1.4f, 5.9f, 0.006f}, 100)};
    for (int i = 0; i < 15; ++i)
        for (int k = 0; k < 60; ++k) made::addBox(deck.geometries[0], {-1.5f + i * 0.2f, -6 + k * 0.2f, -0.1f}, {-1.3f + i * 0.2f, -5.8f + k * 0.2f, 0});
    const Assembled flat = assembleVehicle(drawable(deck), nullptr, nullptr, nullptr);
    Painter flatPainter(flat);
    Viewpoint flatView(flat.least, flat.most);
    const Camera low = flatView.camera(20, 9, 1.45f, 800, 440);
    flatPainter.draw(low, canvas, 0xFF0000, g_crew, one, kNever);
    size_t through = 0, plate = 0;
    for (float x = -1.2f; x < 1.21f; x += 0.01f)  // away from the cover's edges, where a point rightly shows both
        for (float y = -5.4f; y < 5.41f; y += 0.02f) {
            const Vec3 q = Vec3{x, y, 0.006f} - low.eye;
            const float depth = dot(q, low.forward);
            const int px = static_cast<int>(400 + dot(q, low.right) / depth * low.focal * 220), py = static_cast<int>(220 - dot(q, low.up) / depth * low.focal * 220);
            const uint32_t p = one[static_cast<size_t>(py) * 800 + px];
            ++plate;
            through += red(p) > static_cast<int>(p >> 8 & 255) + 30;
        }
    check("1/depth is what runs evenly: a thin cover hides the deck", through == 0 && plate > 100000, std::to_string(through));

    // two sheets at the same place: the first of the model counts, whatever thread draws it
    made::Model twice = deck;
    twice.geometries = {made::box({-1, -1, 0}, {1, 1, 1}, 100), made::box({-1, -1, 0}, {1, 1, 1})};
    const Assembled same = assembleVehicle(drawable(twice), nullptr, nullptr, nullptr);
    twice.geometries.pop_back();
    const Assembled first = assembleVehicle(drawable(twice), nullptr, nullptr, nullptr);
    Painter(same).draw(viewpoint.camera(30, 20, 1.45f, 800, 440), canvas, 0xFF0000, g_crew, one, kNever);
    Painter(first).draw(viewpoint.camera(30, 20, 1.45f, 800, 440), canvas, 0xFF0000, g_crew, five, kNever);
    check("two sheets at the same place: the first one is seen", one == five);

    // windows: what is behind shows through, nothing behind them is lost, and both sides are drawn
    made::Model glass = made::vehicleBody("glass_hi");
    glass.bones.clear(), glass.discs.clear();
    glass.geometries = {made::box({-0.5f, 0, -0.5f}, {0.5f, 0.1f, 0.5f}), made::box({-1, -0.5f, -1}, {1, -0.5f, 1})};
    glass.geometries[1].shader = 0xBD71BDBF;
    glass.geometries[1].index.resize(12), glass.geometries[1].index.erase(glass.geometries[1].index.begin(), glass.geometries[1].index.begin() + 6);
    for (uint32_t& i : glass.geometries[1].index) i = i % 4 + 8;  // one sheet in the plane y = -0.5
    const Assembled pane = assembleVehicle(drawable(glass), nullptr, nullptr, nullptr);
    Painter panePainter(pane);
    const auto point = [&](float yaw, int x, int y) {
        panePainter.draw(cameraAt({0, -0.2f, 0}, yaw, 0, 8, 3.732f), canvas, 0xFFFFFF, g_crew, one, kNever);
        return one[static_cast<size_t>(y) * 800 + x];
    };
    const uint32_t over = point(0, 400, 220), alone = point(0, 485, 220), back = point(180, 400, 220), beside = point(180, 485, 220), nothing = point(0, 20, 20);
    check("a window covers four fifths", alone >> 24 == 204 && beside >> 24 == 204, std::to_string(alone >> 24) + " " + std::to_string(beside >> 24));
    check("what is behind it shows through", over >> 24 == 255 && red(over) > red(alone) + 40, std::to_string(red(over)) + " " + std::to_string(red(alone)));
    check("what is in front of it hides it", back >> 24 == 255 && red(back) > 150, std::to_string(red(back)));
    check("empty is empty", nothing == 0);
    check("nothing is drawn that is too near", [&] {
        panePainter.draw(cameraAt({0, 0.05f, 0}, 0, 0, 0.0f, 3.732f), canvas, 0xFFFFFF, g_crew, one, kNever);
        return one.size() == 800 * 440;
    }());
}

// ------------------------------------------------------------------------------------------------ whole models out of made archives
void loading() {
    made::Game game;
    const int body = game.add(0, made::vehicleBody()), rim = game.add(0, made::rim()), tyre = game.add(1, made::tyre());
    made::Parts broken = made::layOut(made::tyre("broken_hi"));
    made::Bytes packed = made::pack(broken);
    packed.back() ^= 1;
    const int bad = game.add(0, "broken_hi", packed, broken);
    const int none = game.add(1, part("none_hi", {}, {}));
    const int root = game.add(1, part("w_hi", {{"wap_receiver", -1, {}}}, {made::box({0, 0, 0}, {5, 5, 5})})), receiver = game.add(1, part("w_receiver_hi", {{"aap_receiver", -1, {}}}, {made::box({0, 0, 0}, {1, 0.1f, 0.2f})}));
    game.vehicle("cart", body, -1, rim, tyre), game.vehicle("hurt", body, bad, rim, bad), game.vehicle("lost", bad, -1, rim, tyre), game.vehicle("none", none, -1, -1, -1);
    game.item(5, {{static_cast<int16_t>(root), 3}, {static_cast<int16_t>(receiver), 1}, {static_cast<int16_t>(bad), 1}});
    game.item(6, {{static_cast<int16_t>(bad), 0}}), game.item(7, {{99, 0}});
    game.write();
    Archives archives;
    archives.open(game.folder().path().wstring());
    const Index index = game.index();
    Assembled a;
    std::string why;
    check("a vehicle out of the archives", loadModel(archives, index, 0, g_crew, a, kNever, why) && a.wheels == 4 && a.geometries.size() == 4, why);
    check("a bed and a tyre that cannot be read are left out, the vehicle stays", loadModel(archives, index, 1, g_crew, a, kNever, why) && a.wheels == 4 && a.geometries.size() == 3, why);
    check("a body that cannot be read is a failure", !loadModel(archives, index, 2, g_crew, a, kNever, why) && why == "wrong checksum", why);
    check("a model without a triangle cannot be shown", !loadModel(archives, index, 3, g_crew, a, kNever, why) && why == "it has no triangles", why);
    check("an item without one of its parts", loadModel(archives, index, 4, g_crew, a, kNever, why) && a.parts == 2 && a.look[0][0] == kItemPlastic, why);
    check("an item without its root is a failure", !loadModel(archives, index, 5, g_crew, a, kNever, why) && why == "wrong checksum", why);
    check("a row that points nowhere", !loadModel(archives, index, 6, g_crew, a, kNever, why) && why == "nothing in the index", why);
    check("numbers outside", !loadModel(archives, index, 7, g_crew, a, kNever, why) && !loadModel(archives, index, -1, g_crew, a, kNever, why));
    int wrong = 0, whole = 0;
    for (int model : {0, 4})
        for (int n = 1; n < 120; ++n) {  // asked for, given up and asked for again: `stop` is true only once
            std::atomic<int> count{0};
            const bool good = loadModel(archives, index, model, g_crew, a, [&] { return ++count == n; }, why);
            whole += good;
            wrong += good ? a.wheels != (model ? 0 : 4) || a.geometries.size() != (model ? 1u : 4u) : !why.empty();
        }
    check("a part that was only cut off is never taken for one that cannot be read", wrong == 0 && whole > 0, std::to_string(wrong));
    std::atomic<int> asked{0};
    check("stop ends the loading without a reason", !loadModel(archives, index, 0, g_crew, a, [&] { return ++asked > 2; }, why) && why.empty(), why);
}

// The same with the pieces the menu gives.
void loadingPieces() {
    made::Game game;
    const int body = game.add(0, made::vehicleBody()), rim = game.add(0, made::rim()), tyre = game.add(1, made::tyre());
    made::Parts broken = made::layOut(made::tyre("broken_hi"));
    made::Bytes packed = made::pack(broken);
    packed.back() ^= 1;
    const int bad = game.add(0, "broken_hi", packed, broken);
    const int root = game.add(1, part("w_hi", {{"wap_receiver", -1, {}}}, {made::box({0, 0, 0}, {5, 5, 5})}));
    const int receiver = game.add(1, part("w_receiver_hi", {{"aap_receiver", -1, {}}, {"wap_sight", 0, made::at(0.5f, 0, 0.2f)}}, {made::box({0, 0, 0}, {1, 0.1f, 0.2f})}));
    const int sight = game.add(0, part("w_sight_hi", {{"aap_sight", -1, {}}}, {made::box({0, 0, 0}, {0.1f, 0.1f, 0.1f})}));
    game.vehicle("cart", body, -1, rim, tyre);
    game.write();
    Archives archives;
    archives.open(game.folder().path().wstring());
    const Index index = game.index();
    const auto of = [&](int row, uint8_t kind, uint32_t bone = 0) { return made::piece(game.row(row), kind, bone); };
    Assembled a;
    std::string why;
    Kept kept;
    const auto load = [&](int model, const std::vector<VsPiece>& pieces) { return loadPieces(archives, index, model, pieces, kept, g_crew, a, kNever, why); };
    check("a weapon out of its pieces, not in the index", load(-1, {of(root, kVsRoot), of(sight, kVsPart), of(receiver, kVsPart)}) && a.parts == 3 && kept.count() == 3, why);
    check("the sight sits on its bone", near3(a.most, {1, 0.1f, 0.3f}), say(a.most));
    check("the sight comes off, nothing is read", load(-1, {of(root, kVsRoot), of(receiver, kVsPart)}) && a.parts == 2 && kept.count() == 3 && near3(a.most, {1, 0.1f, 0.2f}), why);
    check("a part that cannot be read is left out", load(-1, {of(root, kVsRoot), of(receiver, kVsPart), of(bad, kVsPart)}) && a.parts == 2, why);
    check("a root that cannot be read is a failure", (kept = Kept(), !load(-1, {of(bad, kVsRoot), of(receiver, kVsPart)})) && why == "wrong checksum", why);
    VsPiece moved = of(sight, kVsPart);
    moved.key ^= 1;
    check("another model at that place is not shown", load(-1, {of(root, kVsRoot), of(receiver, kVsPart), moved}) && a.parts == 2, why);
    check("no pieces and no number in the index", !load(-1, {}) && !load(99, {of(sight, kVsBody)}) && why == "not in the index", why);
    check("a vehicle with a part and its own wheels", load(0, {of(sight, kVsBody)}) && a.wheels == 4 && a.parts == 1, why);
    check("with others", load(0, {of(tyre, kVsRim), of(rim, kVsTyre)}) && a.wheels == 4 && a.parts == 0, why);
    int wrong = 0, whole = 0;
    for (int n = 1; n < 160; ++n) {  // cut off anywhere: no reason, and nothing half stays behind
        Kept fresh;
        std::atomic<int> count{0};
        const std::vector<VsPiece> pieces{of(root, kVsRoot), of(receiver, kVsPart), of(sight, kVsPart)};
        const bool good = loadPieces(archives, index, -1, pieces, fresh, g_crew, a, [&] { return ++count >= n; }, why);
        whole += good;
        wrong += good ? a.parts != 3 : !why.empty();
        wrong += !loadPieces(archives, index, -1, pieces, fresh, g_crew, a, kNever, why) || a.parts != 3;
    }
    check("cut off and asked again it is whole", wrong == 0 && whole > 0, std::to_string(wrong) + " " + std::to_string(whole));

    // what is kept: the oldest goes, what is in use stays whatever it weighs
    Kept small;
    const auto heavy = [] {
        Drawable d;
        d.geometries.resize(1);
        d.geometries[0].index.resize(Kept::kMostKept / 4 / 3);
        return d;
    };
    for (uint64_t key = 1; key <= 6; ++key) small.tidy(), small.put(key, heavy()), small.trim();
    check("the oldest go", !small.find(1) && !small.find(4) && small.find(5) && small.find(6) && small.bytes() <= Kept::kMostKept, std::to_string(small.count()));
    small.tidy();
    for (uint64_t key = 11; key <= 14; ++key) small.put(key, heavy());
    small.trim();
    check("what is in use stays", small.count() == 4 && small.find(11) && small.find(14), std::to_string(small.count()));
}

// Work for another model has to end within 20 ms, so every step asks again and again, also behind the reading.
void cuttingOff() {
    made::Model many = made::vehicleBody();
    while (many.geometries.size() < 40) many.geometries.push_back(made::box({-1, -2, 0}, {1, 2, 1}));
    Drawable rim = drawable(made::rim()), tyre = drawable(made::tyre());
    std::atomic<int> asked{0};
    const Stop counting = [&] { ++asked; return false; };
    const Assembled whole = assembleVehicle(drawable(many), nullptr, &rim, &tyre, counting);
    const int placed = static_cast<int>(whole.placed.size());
    check("assembling asks for every geometry and every placed one", asked >= 40 + placed, std::to_string(asked) + " for " + std::to_string(placed));
    asked = 0;
    const Painter painter(whole, counting);
    check("so does the painter when it copies the model", painter.whole() && asked >= placed, std::to_string(asked));
    int wrong = 0;
    for (int n = 1; n <= asked; ++n) {  // true only once: the painter must not forget it
        int count = 0;
        wrong += Painter(whole, [&] { return ++count == n; }).whole();
    }
    check("a painter that was cut off anywhere is not whole", wrong == 0, std::to_string(wrong));

    // 400,000 triangles of lamps on bones with long names, in one layer over the other: every step is slow with them
    made::Model large = made::vehicleBody();
    for (int part = 0; part < 6; ++part) {
        made::Geometry g;
        g.shader = 0x389206D1, g.numbers = made::BoneNumbers::oneWord;
        for (int y = 0; y < 180; ++y)
            for (int x = 0; x < 180; ++x) g.at.push_back({x * 0.02f, y * 0.02f, part * 0.1f}), g.normal.push_back({0, 0, 1}), g.bone.push_back(1);
        for (uint32_t y = 0; y < 179; ++y)
            for (uint32_t x = 0; x < 179; ++x)
                for (const uint32_t i : {0u, 1u, 180u, 1u, 181u, 180u}) g.index.push_back(y * 180 + x + i);
        large.geometries.push_back(std::move(g));
    }
    const made::Parts parts = made::layOut(large);
    const made::Bytes packed = made::pack(parts);
    made::Game game;
    game.vehicle("large", game.add(0, large.name, packed, parts), -1, -1, -1);
    game.write();
    Archives archives;
    archives.open(game.folder().path().wstring());
    const Index index = game.index();
    {
        Assembled a;
        std::string why;
        loadModel(archives, index, 0, g_crew, a, kNever, why);
        const int before = starts::g_count;
        for (int model = 0; model < 3; ++model) {
            loadModel(archives, index, 0, g_crew, a, kNever, why);
            Painter p(a);
            std::vector<uint32_t> picture;
            for (int i = 0; i < 5; ++i) p.draw(cameraAt({}, 0, 0, 20, 3.7f), {}, 0, g_crew, picture, kNever);
        }
        check("the helpers stay: no model, no picture and no step starts a thread", starts::g_count == before, std::to_string(starts::g_count - before));
    }
    times::Watch watch;
    const double longest = times::best(8, [&] {
        watch.begin();
        {
            Assembled a;
            std::string why;
            if (!loadModel(archives, index, 0, g_crew, a, std::ref(watch), why)) return 1e9;
            Painter p(a, std::ref(watch));
            Viewpoint viewpoint(a.least, a.most);
            std::vector<uint32_t> picture;
            p.draw(viewpoint.camera(145, 12, 1.45f, 1600, 880), {1600, 880, 2}, 0xB42238, g_crew, picture, std::ref(watch));
        }
        return watch.end();
    }, 3);
    std::printf("the longest stretch of work without a question: %.1f ms\n", longest);
    check("no step works longer than 15 ms without asking", longest <= 15, std::to_string(longest) + " ms");
}

void helpers() {
    std::atomic<int> sum{0}, seen{0};
    const auto collect = [&](int i, int who) { sum += i, seen |= 1 << who; };
    Helpers(4).share(100, collect);
    check("every piece of work once", sum == 4950 && (seen & ~31) == 0);
    {
        const int before = starts::g_count;
        int expected = sum;
        Helpers crew(4);
        const auto rounds = [&] {
            for (int round = 0; round < 300; ++round) {
                const int count = 1 + round % 7;
                crew.share(count, collect);
                expected += count * (count - 1) / 2;
            }
            return sum == expected;
        };
        check("one crew does many rounds, every piece once", rounds(), std::to_string(sum));
        check("four are the most", crew.most() == 4 && Helpers(-3).most() == 0);
        crew.sendHome(), crew.sendHome();
        check("and four threads are started for all of them", starts::g_count - before == 4, std::to_string(starts::g_count - before));
        check("sent home: the next round starts others", rounds() && (crew.sendHome(), starts::g_count - before == 8), std::to_string(starts::g_count - before));
        sum = 0;
    }
    {  // the crew outlives the models, and every model has a heap of its own
        Helpers crew(4);
        std::atomic<int> foreign{0};
        for (int model = 0; model < 20; ++model) {
            const OwnHeap heap;
            void* const own = heapHere();
            std::vector<std::vector<int>> kept(64);
            crew.share(64, [&](int i, int) { foreign += heapHere() != own, kept[i].assign(1000, i); });
        }
        check("helpers take their memory where this thread takes it", foreign == 0, std::to_string(foreign));
    }
    Helpers(4).share(100, collect);
    bool caught = false;
    try {
        Helpers(4).share(100, [](int i, int) { if (i == 50) throw std::runtime_error("x"); });
    } catch (const std::runtime_error&) {
        caught = true;
    }
    check("a fault of a helper arrives here", caught);
    Helpers(4).share(0, [&](int, int) { sum = 0; });
    check("nothing to do", sum == 4950);
    Helpers(0).share(100, [&](int, int who) { sum += who; });
    Helpers(-3).share(100, [&](int, int who) { sum += who; });
    check("no helpers: this thread does it alone", sum == 4950);
}

// In the game the helpers stand behind the game's own threads, and those may want every processor. Then a helper gets one now and then, for a moment.
void helpersOnAFullComputer() {
    const auto wait = [](const auto& until) { return times::best(0, [&] { return until() ? 0.0 : 1.0; }, 1, 10000) == 0; };
    std::atomic<size_t> stack{1 << 30};
    std::atomic<int> inside{0}, behindAll{0};
    Helpers(2).share(3, [&](int, int who) {  // three pieces, and nobody takes a second one before all three are taken
        if (who) {
            for (size_t there = times::stackThere(), least = stack; there < least && !stack.compare_exchange_weak(least, there);) {}
            behindAll += wait([] { return GetThreadPriority(GetCurrentThread()) == THREAD_PRIORITY_BELOW_NORMAL; });
        }
        ++inside;
        wait([&] { return inside == 3; });
    });
    check("a helper's stack is there from the beginning: with no memory left it cannot run out of it", stack >= 64 * 1024 && stack < 1 << 30, std::to_string(stack));
    check("both helpers work behind everything else", behindAll == 2, std::to_string(behindAll));

    const double never = times::best(500, [] {
        const times::FullComputer full;
        const auto begin = times::Clock::now();
        for (int i = 0; i < 20; ++i) g_crew.share(40, [](int, int) { for (volatile int k = 0; k < 2000; k = k + 1) {} });
        return times::msSince(begin);
    });
    std::printf("full computer: 20 rounds with four helpers in %.0f ms\n", never);
    check("nobody waits for helpers that get no processor", never <= 500, std::to_string(never) + " ms");
    {
        Helpers crew(4);
        int done = 0;
        {
            const starts::Gate gate(0);
            for (int i = 0; i < 20; ++i) crew.share(40, [&](int, int who) { done += who == 0; });
        }
        check("nor for helpers that cannot even start", done == 800, std::to_string(done));
    }

    const auto one = [] {
        std::atomic<bool> inside{false}, taken{false};
        std::unique_ptr<times::FullComputer> full;
        times::Clock::time_point begin;
        Helpers(1).share(2, [&](int, int who) {
            if (!who) {  // waits until the helper has begun, and then others take its processor away
                for (int i = 0; !inside && i < 5000; ++i) Sleep(1);
                full = std::make_unique<times::FullComputer>();
                begin = times::Clock::now();
                taken = true;
                return;
            }
            inside = true;
            while (!taken) YieldProcessor();
            for (const double until = times::ownMs() + 5; times::ownMs() < until;) {}
        });
        return times::msSince(begin);
    };
    const double middle = times::best(250, [&] {
        double sum = 0;
        for (int i = 0; i < 6; ++i) sum += one();
        return sum;
    });
    std::printf("full computer: six that were in the middle of 5 ms of work ended after %.0f ms together\n", middle);
    check("one that has begun is pulled forward", middle <= 250, std::to_string(middle) + " ms");
}

// 5,000 models with one to eight changed bytes: whatever comes out, nothing may crash or hang.
void damage() {
    made::Model body = made::vehicleBody();
    body.geometries.push_back(made::box({-0.5f, -1, 0.5f}, {0.5f, 1, 0.9f}, 34));
    body.geometries[1].shader = 0x389206D1, body.geometries[1].numbers = made::BoneNumbers::fourWords;
    body.geometries.push_back(made::box({-0.4f, -0.9f, 0.9f}, {0.4f, 0.9f, 1}, 0));
    body.geometries[2].places = made::Places::floats, body.geometries[2].shader = 0xBD71BDBF;
    const made::Parts good = made::layOut(body);
    const Drawable rim = drawable(made::rim()), tyre = drawable(made::tyre());
    std::mt19937 dice(20261223);
    const auto below = [&](size_t n) { return static_cast<size_t>(dice() % n); };
    int read_ = 0, drawn = 0;
    double longest = 0;
    std::vector<uint32_t> picture;
    for (int round = 0; round < 5000; ++round) {
        made::Parts p = good;
        for (size_t n = 1 + below(8); n--;) {
            made::Bytes& b = below(4) ? p.system : p.graphics;  // the structures more often: there a byte does more harm
            b[below(b.size())] = static_cast<uint8_t>(dice());
        }
        const double begin = times::ownMs();  // of this thread: a busy computer makes no model slower
        Drawable d;
        std::string why;
        if (read(p, d, why)) {
            ++read_;
            Drawable r = rim, t = tyre;
            const Assembled a = assembleVehicle(std::move(d), nullptr, &r, &t);
            Painter painter(a);
            Viewpoint viewpoint(a.least, a.most);
            drawn += painter.draw(viewpoint.camera(static_cast<float>(round), 20, 1.45f, 240, 132), {240, 132, 2}, 0x808080, g_alone, picture, kNever);
        } else if (why.empty()) {
            check("a refusal has a reason", false, std::to_string(round));
        }
        longest = std::max(longest, (times::ownMs() - begin) / 1000);
    }
    check("5,000 damaged models: no crash, no hang", longest < 1 && drawn == read_, std::to_string(longest) + " s");
    check("some of them are still readable, many are not", read_ > 1000 && read_ < 4900, std::to_string(read_));

    // the same with the packed bytes: nearly all of them have to be refused
    made::Game game;
    const made::Parts small = made::layOut(made::rim());
    const made::Bytes packed = made::pack(small);
    std::vector<int> rows;
    for (int i = 0; i < 300; ++i) {
        made::Bytes b = packed;
        for (size_t n = 1 + below(8); n--;) b[below(b.size())] ^= static_cast<uint8_t>(1 + below(255));
        rows.push_back(game.add(i & 1, "rim_hi", b, small));
    }
    game.write();
    Archives archives;
    archives.open(game.folder().path().wstring());
    int passed = 0;
    for (const int row : rows) {
        Bytes out;
        std::string why;
        passed += readResource(archives, game.index().files[row], out, kNever, why);
    }
    check("300 damaged files are refused; only a change between two streams can stay unseen", passed <= 6, std::to_string(passed));
}

}  // namespace

int main() {
    starts::withoutConsole();
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);  // "no hang" is a time, and other programs may keep every core busy
    places();
    ids();
    unpacking();
    geometry();
    vehicles();
    changes();
    items();
    looks();
    pictures();
    loading();
    loadingPieces();
    cuttingOff();
    helpers();
    helpersOnAFullComputer();
    damage();
    return vtest::finish("madetest");
}
