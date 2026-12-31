// The menu's names for throwing people and cars and for the shockwave. The work is in menu/features/people.throws.cpp.
// throwEntity is what vh.throw of a mod comes to: nobody of the story either, nor a car one of them sits in.
[[nodiscard]] bool throwEntity(const Entity& e, Vector3 v) { return vinco::people::throwOut(e, v, true); }  // false: refused, or it could not be done
const char* notThrown(const Entity& e) { return vinco::people::notThrown(e, true); }                        // after that no: why, in a word
void tickThrows() { vinco::people::tickThrows(GetTickCount64()); }
vinco::Answer shockwaveAnswer() {
    return vinco::people::shockwave(kShockRadii[std::clamp(g_shockRadius, 0, static_cast<int>(std::size(kShockRadii)) - 1)],
                                    kShockStrengths[std::clamp(g_shockStrength, 0, static_cast<int>(std::size(kShockStrengths)) - 1)]);
}
int shockwave() { return static_cast<int>(shockwaveAnswer().amount); }
void shockwaveNow() { host::tell(shockwaveAnswer()); }
