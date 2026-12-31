// Grip, and what the rows for grip, stance and tyres ask about a model: menu/features/carcare. The class is the one of our vehicle list, which
// files the armed and police aircraft and boats under "emergency". tests/vehiclekindtest.cpp goes through the whole list.
int g_gripPick = 0;
vinco::carcare::Kind vehicleKind(uint64_t model) {
    using vinco::carcare::Kind;
    for (const uint64_t bicycle : {0x70D54E4D43616BCBull, 0xC90B5928E300DA7Full, 0xB8A9409BD69C586Cull, 0xC6886898E7AAE4AFull})  // bmx, cruiser, scorcher, tribike
        if (model == bicycle) return Kind::bicycle;
    for (const uint64_t noWheels : {0x27169B29EB40B641ull, 0x6C0088BE0B1440A1ull, 0x58FC7079F9A30ABAull, 0x8BE72B3190F3264Eull, 0x785D0AEFE4DFABBBull, 0x12AD0BECCB5DE87Cull})  // cargobob, lazer, polmav, valkyrie, crake, coastguard
        if (model == noWheels) return Kind::other;
    const std::string cls = g_catalogLogger ? g_catalogLogger->Describe("vehicle", "spawn_key64", model).modelClass : std::string();
    for (const char* const none : {"boat", "plane", "helicopter", "aircraft", "trailer", "train"})  // our list has its trains among the trailers
        if (cls == none) return Kind::other;
    return cls == "motorcycle" ? Kind::motorbike : Kind::car;
}
bool roadVehicle(uint64_t model) { return vehicleKind(model) != vinco::carcare::Kind::other; }
void tickTyreRows();
void tickGrip() {
    vinco::carcare::pressDown(vinco::modeldrive::g_now.of(vinco::modeldrive::grip, g_gripPick));
    vinco::carcare::tick(GetTickCount64());
    tickTyreRows();
}
