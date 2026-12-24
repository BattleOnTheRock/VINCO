// The list of models: where each lies in the game's archives, which belong to a vehicle and which to a weapon or tool.
// Everything takes the list as a parameter; builtIndex() is the real one, made by tools/make_model_index.py.
#pragma once
#include <cstdint>
#include <string>

namespace studio {

struct FileRow    { const char* name; uint8_t archive; uint32_t page, packed, system, graphics; };  // archive: 0 levels.rpf, 1 data.rpf; page of 4096 bytes; sizes in bytes
struct VehicleRow { const char* name; int16_t body, bed, rim, tyre; };                              // numbers into the file rows, -1 none; sorted by name
struct PartRow    { int16_t file; uint8_t tone; };                                                  // tone: 0 plain, 1 plastic, 2 bright metal, 3 dark metal
struct ItemRow    { uint32_t key; uint16_t first, count; };                                         // into the part rows, the root first; sorted by key

struct Index {
    const FileRow* files; int fileCount;
    const VehicleRow* vehicles; int vehicleCount;
    const ItemRow* items; int itemCount;
    const PartRow* parts; int partCount;
};

const Index& builtIndex();

// "cars/<model>" or "items/<8 hex digits>", capitals do not matter. The model's number: the vehicles from 0 on, behind them the items. -1: not in the list or no id at all.
int findModel(const Index& index, const wchar_t* id);
int modelCount(const Index& index);
std::string idOf(const Index& index, int model);

}  // namespace studio
