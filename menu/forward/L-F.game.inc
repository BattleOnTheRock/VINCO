    // What is behind these: menu/lua/game_side.inc.
    uint64_t ticks() override { return vhlua::ticks(); }
    uint64_t runNumber() override { return vhlua::runNumber(); }
    uint64_t waitedNs() override {
        static const double nsEach = [] { LARGE_INTEGER second; return QueryPerformanceFrequency(&second), 1e9 / static_cast<double>(second.QuadPart); }();
        return static_cast<uint64_t>(static_cast<double>(vinco::detail::waited) * nsEach);
    }
    uint32_t apiLevel() override { return 0x000C00; }  // of the functions of vh; it never grows (docs/lua-api.md, vh.version)
    uint32_t vincoVersion() override { return VINCO_RELEASE_NUMBER; }
    void log(const std::string& line) override { logLine(("VINCO: lua: " + line).c_str()), vhfaults::luaSaid(line); }
    void modFailed(const std::string& folder, const std::string& why) override { vhfaults::scriptError(folder, why); }
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) override { return vhlua::callNative(id, cells, count); }
    Entity create(uint64_t model, lh::ModelKind kind, Vector3 at, float heading) override { return vhlua::create(model, kind, at, heading); }
    uint32_t askObject(uint64_t model, Vector3 at, std::string* why) override { return vhlua::askObject(model, at, why); }
    int askedObject(uint32_t ticket, Entity* out) override { return vhlua::askedObject(ticket, out); }
    void forgetObject(uint32_t ticket) override { vhlua::forgetObject(ticket); }
    lh::Model modelOf(uint64_t key) override { return vhlua::modelOf(key); }
    lh::Model modelNamed(const std::string& name) override { return vhlua::modelNamed(name); }
    lh::FittedParts partsOn(Entity vehicle) override { return vhlua::partsOn(vehicle); }
    bool setPart(Entity vehicle, uint32_t id, bool on) override { return vhlua::setPart(vehicle, id, on); }
    bool arm(Entity who, uint32_t weapon) override { return who.valid() && (who != Entity(me()) || vhsaves::may("The weapons you own.", nullptr)) && giveWeaponTo(who, weapon); }
    bool keyHeld(int code) override { return ::keyHeld(code); }  // only while the game window is in front
    int markerMake(Vector3 at, uint32_t style, Entity follow) override { return vhlua::markerMake(at, style, follow); }
    bool markerTo(int id, Vector3 at) override { return vhlua::markerTo(id, at); }
    bool markerGone(int id) override { return vhlua::markerGone(id); }
    bool markerLook(int id, Look what, uint32_t hash) override { return vhlua::markerLook(id, what, hash); }
    bool markerSize(int id, float size) override { return vhlua::markerSize(id, size); }
    bool goods(const std::string& group, std::vector<Good>* out, std::string* why) override { return vinco::goods::forMods(group, out, why); }
    bool carried(std::vector<Carried>* out, std::string* why) override { return vhlua::carried(out, why); }
    std::string weatherName(uint32_t hash) override { return vinco::weather::wordsOf(hash); }
    bool weather(Weather* out) override {
        const vhgs::Weather w = vhgs::readWeather();
        const vinco::skies::Change c = vhgs::changeOf(w);
        *out = {c.seen(), c.coming(), c.coming() ? c.part : 0.f};
        return w.ok;
    }
