// Uniforms on Jason or Lucia: police, special units, forces, rescue and service looks, and their single pieces (2026-12-19). Included by
// menu.cpp after armour.inc, inside its namespace. menu/features/dresser does the work and says how; here are only the rows of the page
// Look. None of it changes the save: the game puts your saved outfit back after a load, "Keep after loads" puts the uniform on again then.
// "Unlock the uniform pieces in your wardrobe" is the one row that does: it goes through the clothing library's own add queue.
void loadClothing();
std::string clothesWhy();
namespace vhuni {
#include "forward/K5.uniforms.inc"
}  // namespace vhuni
