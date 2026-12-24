// A ray that looks for things: true when it meets one, false for a house, the ground or nothing.
bool sweepHit(Vector3 from, Vector3 to, Entity* hitEntity) {
    const vinco::viewing::Hit h = vinco::viewing::ray(from, to, me());
    if (hitEntity) *hitEntity = h.thing;
    return h.any && h.thing.valid();
}
