// For a test that makes up mods of VINCO's own: the program knows ours by their files (menu/mod_grants.h, ownModAsBuilt), and the files of a
// test are not the ones of the build. An object of this type says "the mods in these folders, as they lie there now, came with this build",
// for as long as it lives. Needs the Lua host (LIBS vinco_lua).
#pragma once
#include <initializer_list>
#include <string>
#include <vector>

#include "../../menu/mod_grants.h"

namespace vtest {

class OwnModsAsNow {
public:
    OwnModsAsNow(const std::wstring& root, std::initializer_list<const char*> folders) {
        for (const char* folder : folders) {
            One one{folder, {}, vhmods::filesOfMod(root + L"\\" + std::wstring(folder, folder + std::char_traits<char>::length(folder)))};
            one.sum = vhmods::sumOfMod(one.files);
            kept_.push_back(std::move(one));
        }
        for (const One& one : kept_) {  // after the last one is kept: the texts do not move any more
            mods_.push_back({one.folder.c_str(), one.sum.c_str(), static_cast<unsigned>(files_.size()), static_cast<unsigned>(one.files.size())});
            for (const vhmods::OwnFile& f : one.files) files_.push_back({f.path.c_str(), f.sum.c_str()});
        }
        list_ = {mods_.data(), mods_.size(), files_.data()};
        vhmods::ownListForTests(&list_);
    }
    ~OwnModsAsNow() { vhmods::ownListForTests(nullptr); }
    OwnModsAsNow(const OwnModsAsNow&) = delete;
    OwnModsAsNow& operator=(const OwnModsAsNow&) = delete;

private:
    struct One { std::string folder, sum; std::vector<vhmods::OwnFile> files; };
    std::vector<One> kept_;
    std::vector<vhmods::OwnList::File> files_;
    std::vector<vhmods::OwnList::Mod> mods_;
    vhmods::OwnList list_;
};

}  // namespace vtest
