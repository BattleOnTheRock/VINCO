// Release test: parts of Better Life switched on for a test, beside what you have on yourself (2026-12-22). A run nobody watches
// skipped the cab, the documents and the city because their parts were off. What the mod saved stands aside meanwhile and comes back,
// with the parts as they were, also when the game ended in the middle (lifeBegin, lifeEnd, lifeRecover in release_new.inc).
// Included by release_test.inc before the probes.
bool lifeBegin();
void lifeEnd();
bool modToggle(const std::string& page, const std::string& label, bool on);
std::string modSays(const std::string& page, const std::string& label);
constexpr const char* kLifeFolder = "better-life";
std::string partsOn(std::initializer_list<const char*> names) {  // "" or what is missing
    if (!lifeBegin()) return "Better Life does not run";
    std::string missing;
    for (const char* n : names) if (!modToggle("Better Life", n, true)) missing += std::string(missing.empty() ? "" : ", ") + n;
    return missing.empty() ? "" : "no such part: " + missing;
}
void partsOff() { lifeEnd(); }
