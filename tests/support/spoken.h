// Everything a feature has said in its test has to be there in the menu's other languages as well: the sentences go through the menu's own
// lookup (menu/lang.h) with the shipped tables, so a line of a table that never matches is found.
#pragma once
#include <set>
#include <string>
#pragma warning(push)
#pragma warning(disable : 4459)  // a test may have a "g" of its own
#include "../../menu/lang.h"
#pragma warning(pop)
#include "check.h"

namespace vtest {

inline std::string inLanguage(int language, const std::string& english) {
    vhlang::current() = language;
    const std::string out = vhlang::tr(english);
    vhlang::current() = vhlang::EN;
    return out;
}
inline void checkSpoken(const std::string& source, const std::set<std::string>& said) {
    vhlang::load(source);
    check("languages: the tables are there", vhlang::entries(vhlang::DE) > 1000 && vhlang::entries(vhlang::ES) > 1000, source);
    for (const std::string& words : said)
        for (const int language : {vhlang::DE, vhlang::ES})
            check(std::string("languages: ") + vhlang::kCode[language] + ": " + words, inLanguage(language, words) != words);
}

}  // namespace vtest
