// The stores of the mods while their own tests run: each is put beside the mod (store.before-test.json) before a test writes one of its own,
// and comes back afterwards, also at the next start when the game ended in between. For release_mods.inc (the test version) and
// lua_tests.inc (the normal one): both leave the same file, so either puts back what the other one had to leave.
#pragma once
namespace vhrt {
// Every look at these files is one at the disk itself, so what the mods have just saved has to be there.
std::filesystem::path storeOf(const std::string& folder) { return filecore::settle(), scriptsFolder() / std::filesystem::u8path(folder) / L"store.json"; }
std::filesystem::path storeKept(const std::string& folder) { return storeOf(folder).parent_path() / L"store.before-test.json"; }
std::string wholeFile(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return in ? std::string(std::istreambuf_iterator<char>(in), {}) : std::string();
}
void storeAside(const std::string& folder) {  // once; an own store of the player is never written over
    std::error_code ec;
    if (std::filesystem::exists(storeKept(folder), ec)) return;
    if (std::filesystem::exists(storeOf(folder), ec)) std::filesystem::copy_file(storeOf(folder), storeKept(folder), ec);
    else writeFileAtomic(storeKept(folder), "{}");
}
bool storeBack(const std::string& folder) {
    std::error_code ec;
    if (!std::filesystem::exists(storeKept(folder), ec)) return true;
    std::filesystem::copy_file(storeKept(folder), storeOf(folder), std::filesystem::copy_options::overwrite_existing, ec);
    if (!ec) std::filesystem::remove(storeKept(folder), ec);
    return !ec;
}
std::string iniName(const std::filesystem::path& manifest, const std::string& otherwise) {
    std::istringstream in(wholeFile(manifest));
    for (std::string l; std::getline(in, l);)
        if (l.rfind("name", 0) == 0 && l.find('=') != std::string::npos) {
            l = l.substr(l.find('=') + 1);
            while (!l.empty() && isspace(static_cast<unsigned char>(l.back()))) l.pop_back();
            while (!l.empty() && isspace(static_cast<unsigned char>(l.front()))) l.erase(0, 1);
            if (!l.empty()) return l;
        }
    return otherwise;
}
}  // namespace vhrt
