// Metres to what the ray meets, -1 for nothing; what it was when it is a thing.
float ray(Vector3 from, Vector3 to, Entity* entity) {
    const vinco::viewing::Hit h = vinco::viewing::ray(from, to, me());
    if (entity) *entity = h.thing;
    return h.any ? h.distance : -1.f;
}
