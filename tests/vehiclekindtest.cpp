// Which models count as road vehicles for grip, stance, tyres and the siren (menu/forward/K8.grip.inc), over the whole shipped list of vehicles.
// The second opinion are the wheels the 3D module puts on them. Argument: the folder of the source.
#include <windows.h>

#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../menu/features/carcare.h"
#include "../menu/model_drive_core.h"
#include "support/check.h"

namespace {

struct Shown {
    std::string modelClass;
};
struct Names {  // the menu's vehicle list, as far as it is asked here
    std::map<uint64_t, Shown> all;
    Shown Describe(const char*, const char*, uint64_t model) const {
        const auto at = all.find(model);
        return at == all.end() ? Shown{} : at->second;
    }
} g_names;
const Names* g_catalogLogger = &g_names;

}  // namespace
namespace vinco::carcare {
void pressDown(int) {}
void tick(uint64_t) {}
}  // namespace vinco::carcare
#include "../menu/forward/K8.grip.inc"
void tickTyreRows() {}

namespace {

using vinco::carcare::Kind;
std::vector<std::vector<std::string>> table(const std::string& path) {
    std::vector<std::vector<std::string>> rows;
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> cells;
        std::istringstream row(line);
        for (std::string cell; std::getline(row, cell, '\t');) cells.push_back(cell);
        rows.push_back(cells);
    }
    return rows;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("vehiclekindtest <folder of the source>"), 2;
    const std::string source = argv[1];
    std::map<std::string, std::string> wheels;  // model -> where the 3D module has its wheels from
    for (const auto& row : table(source + "/tools/studio_models/vehicles.tsv"))
        if (row.size() > 5) wheels[row[0]] = row[5];
    check("the table of wheels is there", wheels.size() > 200);

    int vehicles = 0, road = 0, compared = 0;
    for (const auto& row : table(source + "/VINCO_ModelNames.tsv")) {
        if (row.size() < 5 || row[0] != "vehicle") continue;
        const uint64_t model = std::stoull(row[2], nullptr, 16);
        g_names.all[model] = {row[4]};
        const std::size_t open = row[3].rfind('(');
        const auto at = wheels.find(open == std::string::npos ? std::string() : row[3].substr(open + 1, row[3].size() - open - 2));
        const Kind kind = vehicleKind(model);
        ++vehicles, road += kind != Kind::other;
        if (at != wheels.end() && ++compared && (at->second == "none" || at->second == "aircraft" || at->second == "rail"))
            check("no road vehicle: " + row[3] + ", " + row[4], kind == Kind::other);
        if (row[4] != "emergency" && row[4] != "motorcycle") {
            const bool none = row[4] == "boat" || row[4] == "plane" || row[4] == "helicopter" || row[4] == "trailer";
            if ((kind == Kind::car) == none) check(row[3] + ", " + row[4], false);
        }
        if (row[4] == "motorcycle" && kind != Kind::motorbike && kind != Kind::bicycle) check(row[3] + ": on two wheels", false);
    }
    check("the whole list", vehicles > 300 && compared > 300 && road > 200, std::to_string(vehicles) + " vehicles, " + std::to_string(road) + " for the road, " + std::to_string(compared) + " compared");
    for (const uint64_t model : {0x3B0670BEA7102573ull, 0x813B4B530E463889ull, 0x3E44C05A19E2EBBDull, 0x833F7939ECB6A4E3ull, 0x9F174535F0776A5Bull, 0x0BB9FDEFC4BDE3DBull})
        check("the other emergency vehicles stay on the road", roadVehicle(model), std::to_string(model));  // ambulance, brigade, apc, rhino, firetruk2, riot
    for (const char* const cls : {"boat", "plane", "helicopter", "aircraft", "trailer", "train"})  // you can give a model any class of the list
        g_names.all[1] = {cls}, check(std::string("no road vehicle: the class ") + cls, vehicleKind(1) == Kind::other);
    check("a model the list does not know is a car", vehicleKind(2) == Kind::car);
    check("a bicycle", vehicleKind(0x70D54E4D43616BCBull) == Kind::bicycle);
    return vtest::finish("vehiclekindtest");
}
