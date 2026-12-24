// A file another program may hold for a moment (a virus scanner, an editor): five looks, 20 ms apart.
filecore::Read readPatiently(const std::filesystem::path& path, std::string& text) {
    filecore::Read end = filecore::readWhole(path, text);
    for (int again = 0; end == filecore::Read::held && again < 4; ++again) Sleep(20), end = filecore::readWhole(path, text);
    return end;
}
std::map<std::string, bool> readLuaChoices() {  // folder -> on; read before the first loading
    std::string text;
    if (readPatiently(menuFile(L"VINCO_LuaMods.ini"), text) == filecore::Read::held) {
        g_luaChoicesUnread = true;
        logLine("VINCO: lua: another program holds VINCO_LuaMods.ini: the mods start as their manifests say, and the file stays as it is in this session");
    }
    return vhlua::modChoices(text);
}
