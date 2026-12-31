// The player's protection, switched and lent (borrowed_guard.h). Everything that takes god mode, zero damage or the damage proofs away or
// gives them back goes through setGuards, so that the switches and the body never say different things. Script fiber only.
void setWhole(const Entity& e, bool on) {
    ENTITY::SET_ENTITY_INVINCIBLE(e, on ? TRUE : FALSE);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(e, on ? FALSE : TRUE);
}
vinco::Guards guardsNow() { return {g_wish.you.unharmed, g_more.zeroDamage, g_labs.proofs}; }
void setGuards(const vinco::Guards& want) {
    const Ped p = me();
    g_wish.you.unharmed = want.god;
    if (p.valid()) setWhole(p, want.god);
    if (want.zeroDamage || g_more.zeroDamage) g_more.zeroDamage = want.zeroDamage, moreSetZeroDamage(want.zeroDamage);
    if (want.proofs) {
        g_labs.proofs = true;
        if (p.valid()) labsApplyProofs(p);
    } else if (g_labs.proofs) {
        g_labs.proofs = false, labsRestoreProofs();
    }
}
bool g_gameOutOfReach = false;  // vincoStop has begun: natives do nothing any more
// "Hold your position" holds you, "Fly through everything" whatever it moves.
struct MenuGuards {
    bool reached() const { return !g_gameOutOfReach; }
    void leave(const vinco::Left& l) const {
        if (!vinco::leftbehind::leave(l)) logLine("VINCO: something that was only lent could not be noted for the next menu");
    }
    bool there(const Entity& e) const { return ENTITY::DOES_ENTITY_EXIST(e) != FALSE; }
    vinco::Guards guards() const { return guardsNow(); }
    void setGuards(const vinco::Guards& g) const { ::setGuards(g); }
    void whole(const Entity& e, bool on) const { setWhole(e, on); }
    void still(const Entity& e, bool on) const { ENTITY::FREEZE_ENTITY_POSITION(e, on ? TRUE : FALSE); }
    bool wantsStill(const Entity& e) const { return g_wish.you.throughWalls || (g_wish.you.rooted && e == me()); }
};
// What the menu before had left behind is given back to what this one wants by now (borrowed_guard.h).
bool heldInHand(const Entity& e);   // leaving.inc: a part of this menu, or a mod, holds this one just now
vinco::Left modsHold(const Entity& e);  // leaving.inc
struct NextGuards : MenuGuards {
    bool wantsStill(const Entity& e) const {
        const vinco::moving::Held trip = vinco::moving::held();
        return (g_wish.you.throughWalls && e == mover()) || (g_wish.you.rooted && e == me()) || (trip.thing.valid() && trip.thing == e) || heldInHand(e) || modsHold(e).still;
    }
    bool wantsGhost(const Entity& e) const { return (g_wish.you.throughWalls && e == mover()) || modsHold(e).ghost; }
    bool wantsUnseen(const Entity& e) const { return (g_wish.you.unseen && e == me()) || (g_wish.car.unseen && e == myVehicle()) || modsHold(e).unseen; }
    bool wantsWhole(const Entity& e) const { return (g_wish.you.unharmed && e == me()) || (g_wish.car.unbreakable && e == myVehicle()) || modsHold(e).whole; }
    void whole(const Entity& e, bool on) const { ENTITY::IS_ENTITY_A_VEHICLE(e) ? shieldVehicle(e, on) : setWhole(e, on); }
    void solid(const Entity& e) const { ENTITY::SET_ENTITY_COLLISION(e, TRUE, TRUE, FALSE); }
    void seen(const Entity& e, bool on) const { ENTITY::SET_ENTITY_VISIBLE(e, on ? TRUE : FALSE); }
    void proofs(const Entity& e, int mask) const { ENTITY::SET_ENTITY_PROOFS(e, mask, FALSE); }
    void hurts(const Entity& e) const { if (e == me()) moreSetZeroDamage(false); }
    void noticed(const Entity& e) const { noticedBut(e, g_wish.law.blindPolice, g_wish.law.blindPeople); }
    static void noticedBut(const Entity& e, bool police, bool everybody) {
        const Ped you = me();  // the game keeps it with the player and with the body: a body you have left first
        for (const auto& [native, on] : {std::make_pair(kIgnorePolice, police), std::make_pair(kIgnoreEveryone, everybody)}) {
            if (!(e == you) && ENTITY::DOES_ENTITY_EXIST(e)) setIgnore(native, Ped(e), false);
            setIgnore(native, you, on);
        }
    }
    bool goOn(const Entity& e, const Vector3& goal) const {
        if (!(e == mover())) return false;
        if (const vinco::moving::Held trip = vinco::moving::held(); trip.onward && trip.thing == e) return true;  // you have chosen another goal meanwhile
        const auto undo = std::make_pair(g_undoSpot, g_undoValid);  // it began in the air
        const bool ok = vinco::moving::teleportTo(goal, "where you were on your way", false).outcome == vinco::Outcome::waiting;
        std::tie(g_undoSpot, g_undoValid) = undo;
        return ok;
    }
    void settle(const Entity& e) const {
        if (e == mover()) {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
            float floor = 0.f;
            const bool stands = groundUnder(at, &floor) && at.z - floor < 3.f;
            if (!stands && !ENTITY::IS_ENTITY_IN_WATER(e)) goOn(e, vec(at.x, at.y, 0.f));
        } else if (!(e == me()) && ENTITY::IS_ENTITY_A_PED(e)) {
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, FALSE);
            if (!PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE)) TASK::CLEAR_PED_TASKS(e, FALSE, FALSE);
        }
    }
    void takeAway(const Entity& e) const {
        if (!(e == me()) && !(e == mover())) {
            removeEntity(e);
        } else {  // you are in it, or are it: then it stays, as something of this world
            solid(e), seen(e, !wantsUnseen(e)), whole(e, wantsWhole(e)), still(e, wantsStill(e));
        }
    }
    bool takeUp(const Entity& own) const {
        if (!vinco::body::takeUp(own, GetTickCount64())) return false;
        if (own == me()) whole(own, wantsWhole(own)), settle(own);
        return true;
    }
};
using LentGuard = vinco::BorrowedGuard<MenuGuards>;

// After a reload: what the menu before had lent or held is given back, the protection as soon as the saved switches are back, the hold as
// soon as the ground is there, at most ten seconds after you are.
void gamesOwnCamera() {
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
}
struct {
    std::vector<vinco::Left> list;
    ULONGLONG since = 0;
} g_leftBehind;
void ownPower(const Vehicle& car) {  // of a car that had another one because of its model
    if (!ENTITY::DOES_ENTITY_EXIST(car)) return;
    VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(car, 1.f);
    VEHICLE::MODIFY_VEHICLE_TOP_SPEED(car, 0.f);
}
void takeLeftBehind() {
    g_leftBehind = {vinco::leftbehind::take(), GetTickCount64()};
    if (const size_t n = g_leftBehind.list.size()) ::vhfault::guard(::vhfault::Guard::leftBehind), logLine(("VINCO: the menu before the reload still held, hid or protected something: " + std::to_string(n) + ", given back now").c_str());
    if (vinco::autodrive::Held drive; vinco::leftbehind::takeDrive(drive.you, drive.car)) vinco::autodrive::takeOver(drive);
    if (vinco::leftbehind::takeTime()) {  // the row "Game speed" says its own again as soon as it is read
        MISC::SET_TIME_SCALE(1.f);
        logLine("VINCO: before the reload the world went at another speed: back to the game's own");
    }
    if (int before = 0, ours = 0; vinco::leftbehind::takeClock(before, ours) && CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE() == ours) {  // else somebody has set it since
        CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE(before);
        logLine("VINCO: before the reload the clock ran slower for a sunset: back to its own pace");
    }
    if (Vehicle car; vinco::leftbehind::takePower(car)) {  // the rows say theirs again with the next tick
        ownPower(car);
        logLine("VINCO: before the reload your car drove as it is kept for its model: its own power and top speed are back");
    }
    if (!vinco::leftbehind::takeCamera()) return;
    gamesOwnCamera();
    logLine("VINCO: the menu before the reload showed the picture of a camera of its own: back to the game's");
}
void tickLeftBehind(bool switchesAreBack) {
    auto& list = g_leftBehind.list;
    if (list.empty()) return;
    if (!me().valid()) g_leftBehind.since = GetTickCount64();  // nobody there yet who could be put anywhere
    const bool late = GetTickCount64() - g_leftBehind.since >= 10000;
    NextGuards world;
    for (size_t i = 0; i < list.size();) {
        const bool ground = late || (!list[i].onward && (list[i].still || list[i].ghost) && ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(list[i].who));
        if (vinco::giveLeftBack(world, list[i], ground, switchesAreBack)) list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
        else ++i;
    }
}
void keepLeftBehind() {  // unloaded again before all was given back
    for (const vinco::Left& l : std::exchange(g_leftBehind.list, {})) MenuGuards{}.leave(l);
}
