// The menu's names for throwing people and cars and for the shockwave. The work is in menu/features/people.throws.cpp.
[[nodiscard]] bool throwEntity(const Entity& e, Vector3 v) { return vinco::people::throwOut(e, v); }  // false: refused, or it could not be done
void tickThrows() { vinco::people::tickThrows(GetTickCount64()); }
vinco::Answer shockwaveAnswer() {
    return vinco::people::shockwave(kShockRadii[std::clamp(g_shockRadius, 0, static_cast<int>(std::size(kShockRadii)) - 1)],
                                    kShockStrengths[std::clamp(g_shockStrength, 0, static_cast<int>(std::size(kShockStrengths)) - 1)]);
}
int shockwave() { return static_cast<int>(shockwaveAnswer().amount); }
void shockwaveNow() { host::tell(shockwaveAnswer()); }
