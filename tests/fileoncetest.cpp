// What was made of a file is kept while the file is the same one (menu/file_once.h). No game.
#include <string>

#include "../menu/file_once.h"

#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;

int main() {
    const vtest::TempFolder folder("fileoncetest");
    const fs::path file = folder.path() / "guide.txt", other = folder.path() / "other.txt";
    vhonce::Stamp s;
    check("a file that is not there: read once (there is nothing), then kept as that", !s.fresh(file, 1000) && s.fresh(file, 1010) && s.fresh(file, 2000));
    folder.put("guide.txt", "one\n");
    check("it appears: read", !s.fresh(file, 2100) && s.there);
    check("the same file: not read again", s.fresh(file, 2200) && s.fresh(file, 20000));
    check("after half a minute it is read again, whatever it looks like", !s.fresh(file, 2100 + 30000) && s.fresh(file, 2100 + 30001));
    folder.put("guide.txt", "one\ntwo\n");
    check("another size: read", !s.fresh(file, 40000) && s.fresh(file, 40001));
    std::error_code ec;
    fs::last_write_time(file, fs::last_write_time(file, ec) + std::chrono::seconds(5), ec);
    check("the same size at another time: read", !ec && !s.fresh(file, 40002) && s.fresh(file, 40003));
    folder.put("other.txt", "one\ntwo\n");
    check("another file: read, and the first one again after it", !s.fresh(other, 40004) && s.fresh(other, 40005) && !s.fresh(file, 40006));
    fs::remove(file, ec);
    check("it is gone: read once more (nothing), then kept", !s.fresh(file, 40007) && !s.there && s.fresh(file, 40008));
    return vtest::finish("fileoncetest");
}
