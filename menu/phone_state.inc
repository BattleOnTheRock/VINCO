// Phone apps (2026-12-22): the settings and the apps, for everything before menu/phone.inc (the rows, the Lua mods).
namespace vhphoneui {
const std::vector<std::string> kKeys = {"K", "O", "P", "L", "U"};
bool g_on = true;
int g_key = 0, g_size = 1;  // the size: as the phone, larger, very large
vhphone::Phone g_phone;     // script thread only
}  // namespace vhphoneui
