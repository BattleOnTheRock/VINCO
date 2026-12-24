std::string keyLabel(int vk) {  // as it stands on a key cap
    const char* const cap = vhkeyname::capOf(vk);
    return cap ? cap : vkName(vk);
}
