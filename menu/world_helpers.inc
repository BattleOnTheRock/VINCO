// Helpers for things in the game's world, used by the whole menu: take something away for good, ask what the player aims at, make a vehicle
// indestructible and normal again. Script fiber only. Included early by menu.cpp.
Ped otherCharacter();

// Takes a person, a vehicle or a thing out of the world. True: the game no longer knows it, also when it had gone before. The game only
// removes what a script owns, so it becomes a script's own first. The two story characters are never removed.
bool removeEntity(const Entity& e) {
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e)) return true;
    if (e == me() || e == otherCharacter()) {
        logLine("VINCO: remove: that is one of the two story characters - left alone");
        return false;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
    if (ENTITY::IS_ENTITY_A_PED(e)) {
        Out<Entity> person(e);  // both natives take the address of a handle and empty the handle
        PED::DELETE_PED(person.cell());
        if (!ENTITY::DOES_ENTITY_EXIST(e)) return true;
    }
    Out<Entity> any(e);
    ENTITY::DELETE_ENTITY(any.cell());
    return !ENTITY::DOES_ENTITY_EXIST(e);
}

// Who or what the player aims at freely at this moment; none: nothing, or something the game no longer knows. Never yourself.
Entity aimedAt() {
    Out<Entity> target;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), target.cell())) return {};
    const Entity e = target.value();
    return e.valid() && e != me() && ENTITY::DOES_ENTITY_EXIST(e) ? e : Entity{};
}

// The row Indestructible: everything it changes on a vehicle, for both ways, so that nothing stays behind.
void shieldVehicle(const Vehicle& v, bool on) {
    ENTITY::SET_ENTITY_INVINCIBLE(v, on ? TRUE : FALSE);
    VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, on ? FALSE : TRUE);
    VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, on ? FALSE : TRUE);
}
