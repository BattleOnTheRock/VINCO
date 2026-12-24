    // What is behind these: menu/lua/game_side.inc.
    uint64_t ticks() override { return vhlua::ticks(); }
    uint64_t runNumber() override { return vhlua::runNumber(); }
    uint32_t apiLevel() override { return 0x000C00; }  // of the functions of vh; it never grows (docs/lua-api.md, vh.version)
    uint32_t vincoVersion() override { return VINCO_RELEASE_NUMBER; }
    void log(const std::string& line) override { logLine(("VINCO: lua: " + line).c_str()); }
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) override { return vhlua::callNative(id, cells, count); }
    Entity create(uint64_t model, lh::ModelKind kind, Vector3 at, float heading) override { return vhlua::create(model, kind, at, heading); }
    lh::Model modelOf(uint64_t key) override { return vhlua::modelOf(key); }
    lh::Model modelNamed(const std::string& name) override { return vhlua::modelNamed(name); }
    lh::FittedParts partsOn(Entity vehicle) override { return vhlua::partsOn(vehicle); }
    bool setPart(Entity vehicle, uint32_t id, bool on) override { return vhlua::setPart(vehicle, id, on); }
    bool arm(Entity who, uint32_t weapon) override { return who.valid() && giveWeaponTo(who, weapon); }
    bool keyHeld(int code) override { return ::keyHeld(code); }  // only while the game window is in front
    int markerMake(Vector3 at, uint32_t style, Entity follow) override { return vhlua::markerMake(at, style, follow); }
    bool markerTo(int id, Vector3 at) override { return vhlua::markerTo(id, at); }
    bool markerGone(int id) override { return vhlua::markerGone(id); }
    bool markerLook(int id, Look what, uint32_t hash) override { return vhlua::markerLook(id, what, hash); }
    bool markerSize(int id, float size) override { return vhlua::markerSize(id, size); }
    bool goods(const std::string& group, std::vector<Good>* out, std::string* why) override { return vinco::goods::forMods(group, out, why); }
    std::string weatherName(uint32_t hash) override { return vinco::weather::wordsOf(hash); }
