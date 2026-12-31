// The name a player sees for a person (2026-12-22). A model without a name has one for the catalogues and the logs,
// "Unresolved model 0x...": in a sentence or as a headline it is only noise, so there it is a word.
#pragma once
#include <string>

namespace vhperson {
// "a_f_x_aa_trailerpark_mixed_01": the model's own name of somebody in the street, no words for a player.
inline bool codeName(const std::string& n) {
    return n.size() > 4 && n[1] == '_' && n[3] == '_' && std::string("asgu").find(n[0]) != std::string::npos && std::string("mfy").find(n[2]) != std::string::npos && n.find(' ') == std::string::npos;
}
inline bool nameless(const std::string& n) { return n.empty() || n.rfind("0x", 0) == 0 || n.rfind("Unresolved model ", 0) == 0 || codeName(n); }
inline std::string shown(const std::string& n, bool animal = false) { return !nameless(n) ? n : animal ? "Animal" : "Stranger"; }
// A model made for the story, a mission or an event (2026-12-22): the catalogue says "story", or its name does not begin like the
// people of the street (a_, s_, g_, u_). A model without a name is nobody's: then only the game's own flags count.
inline bool ofStory(const std::string& model, const std::string& kind) {
    if (kind == "story") return true;
    if (nameless(model)) return false;
    return !(model.size() > 2 && model[1] == '_' && std::string("asguASGU").find(model[0]) != std::string::npos);
}
}  // namespace vhperson
