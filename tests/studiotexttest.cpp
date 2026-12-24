// What the studios say in place of a 3D picture (the sentences of menu/studio3d.inc), measured in every language: in the narrowest
// place, over the picture in the inspector's wall view, a sentence must be there to its end.
//   studiotexttest <source folder>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>
#include <string>

#include "../menu/font_widths.h"
#include "../menu/lang.h"
#include "../menu/launch_ui.h"
#include "support/check.h"

namespace {
namespace fs = std::filesystem;
std::string read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}
using Words = std::map<std::string, std::string>;
Words table(const fs::path& source, const std::string& code) {
    Words out;
    std::istringstream in(read(source / "lang" / (code + ".txt")));
    for (std::string l; std::getline(in, l);)
        if (const auto e = vhlang::entryOf(l)) out[e->first] = e->second;
    // a package that is not merged yet has its new texts beside the pieces of the menu
    for (const auto& f : fs::directory_iterator(source / "menu" / "forward")) {
        if (f.path().filename().string().find(".lang.tsv") == std::string::npos) continue;
        std::istringstream rows(read(f.path()));
        for (std::string l; std::getline(rows, l);) {
            std::istringstream cells(l);
            std::string en, de, es;
            if (std::getline(cells, en, '\t') && std::getline(cells, de, '\t') && std::getline(cells, es)) out[en] = code == "de" ? de : es;
        }
    }
    return out;
}
std::string joined(const std::vector<std::string>& lines) {
    std::string s;
    for (const std::string& l : lines) s += (s.empty() ? "" : " ") + l;
    return s;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("studiotexttest <source folder>"), 2;
    const fs::path source = fs::u8path(argv[1]);
    const std::string code = read(source / "menu" / "studio3d.inc"), inspector = read(source / "menu" / "inspect_studio.inc");
    Words sentences;  // by the name of the constant
    const std::regex constant("constexpr const char\\* (k\\w+) = \"([^\"]+)\";");
    for (std::sregex_iterator i(code.begin(), code.end(), constant), end; i != end; ++i) sentences[(*i)[1]] = (*i)[2];
    check("the sentences are found", sentences.size() == 4 && sentences.count("kUnreadable") && sentences.count("kRefused") && sentences.count("kTooSlow") && sentences.count("kNeedsModule"), std::to_string(sentences.size()));

    // The wall view's panel is 476 wide, its picture 444, the sentence has 44 less (drawInspect, drawModel); the value of a fact has 316.
    constexpr float kRoom = 400.f, kPx = 12.5f, kFactRoom = 316.f, kFactPx = 13.5f;
    check("the inspector has these measures", inspector.find("constexpr float kLeftW = 508.f, kRightX = 1428.f;") != std::string::npos && inspector.find("wrapWords(say(no), r.w - 44,") != std::string::npos &&
                                                  inspector.find("return rawWidth(s, 12.5f); }, 2);") != std::string::npos);
    for (const char* lang : {"en", "de", "es"}) {
        const Words words = std::string(lang) == "en" ? Words{} : table(source, lang);
        const auto in = [&](const std::string& english) {
            if (std::string(lang) == "en") return english;
            const auto at = words.find(english);
            check(std::string(lang) + " has: " + english, at != words.end() && !at->second.empty());
            return at == words.end() ? std::string() : at->second;
        };
        for (const char* name : {"kUnreadable", "kRefused"}) {
            const std::string text = in(sentences[name]);
            const auto lines = vhlaunchui::wrapWords(text, kRoom, [&](const std::string& s) { return vhfont::width(s, kPx); }, 2);
            bool fits = !lines.empty() && lines.size() <= 2;
            for (const std::string& l : lines) fits = fits && vhfont::width(l, kPx) <= kRoom;
            check(std::string(lang) + ", over the picture, to its end: " + name, fits && joined(lines) == text, joined(lines));
        }
        in(sentences["kTooSlow"]), in(sentences["kNeedsModule"]);
        for (const char* fact : {"off: too slow on this PC", "module not loaded (VincoStudio.dll)"}) {
            check(std::string("the inspector says: ") + fact, inspector.find(std::string("\"") + fact + "\"") != std::string::npos);
            const std::string text = in(fact);
            check(std::string(lang) + ", as a fact, to its end: " + fact, vhfont::width(text, kFactPx) <= kFactRoom, std::to_string(vhfont::width(text, kFactPx)));
        }
    }
    return vtest::finish("studiotexttest");
}
