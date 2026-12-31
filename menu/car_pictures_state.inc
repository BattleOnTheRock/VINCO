// Pictures of your own cars, for everything that comes before car_pictures.inc: the lists of cars, the garage page, the vehicle studio,
// the pages of the mods.
namespace vhcarpics {
using vinco::carpics::Owner;
bool g_want = false;  // the row "Pictures of your cars": take them, and show them

// Which car is meant. 0: nobody can tell, and then there is no picture.
Owner garageOwner(uint64_t item, uint32_t hash);   // a car of the game's garages, by its item of this moment
uint64_t garageModel(uint32_t hash);               // the model behind such an item, 0: unknown
void garagesRead(const std::vector<Owner>& cars);  // these are there now

// This vehicle is that car of a list, until the game takes it away. LOOK: only while it looks like that, 0: whatever it looks like.
void link(const Vehicle& v, Owner owner, uint64_t look = 0);
uint64_t savedLook(uint64_t model, const std::vector<uint32_t>& parts);  // 0: the game's list of parts is not there yet
void changed(Owner from, Owner to, uint64_t model, uint64_t look);       // a saved car was written anew
void forgotten(Owner owner);                                             // the player took it from the list

// Places are parts of the window. False: no picture of this very car, nothing was drawn, and the row looks as it always did.
bool draw(Owner owner, uint64_t model, float x, float y, float w, float h, float from = 0.f, float to = 1.f);
bool there(Owner owner);
bool newLook(Owner owner, uint64_t model);  // it is shown, and the car looks different now

void deleteAll();
bool modCar(const Entity& car, const std::string& folder, const std::string& id, std::string* why);  // vh.car_mine
std::string modPicture(const std::string& folder, const std::string& id);                            // vh.car_picture; "": none

void studioPress();    // the button of the vehicle workshop
bool studioClear();    // its cards stand aside for the moment of the picture
bool studioWorks();    // between the press and the answer
void tick();
void shutdown();
}  // namespace vhcarpics
