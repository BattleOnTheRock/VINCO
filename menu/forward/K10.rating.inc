// The menu's names for holding the criminal ratings. The work is in menu/features/people.throws.cpp.
void tickCriminalHold() {
    const ULONGLONG now = GetTickCount64();
    if (!g_crimHold || !vinco::people::ratingDue(now)) return;
    vinco::people::StoryPerson both[2];
    for (int c = 0; c < 2; ++c) {
        int tier = kTemperamentNotFound;
        both[c].name = kStoryCharacters[c].name;
        both[c].hash = storyCharacterHash(c, &tier);
        both[c].grade = criminalFromGameTier(tier);
        both[c].wish = std::clamp(g_crimTarget[c], 0, 3);
    }
    vinco::people::holdRating(both, &storyApplyCriminal, now);
}
void criminalHoldRelease() { vinco::people::releaseRating(); }
