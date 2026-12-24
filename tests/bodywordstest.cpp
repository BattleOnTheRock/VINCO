// What the body features say after a fault, in the tables players get: wholly German, wholly Spanish.
//   bodywordstest <folder of the source>
#include <string>

#include "../menu/lang.h"
#include "support/check.h"

int main(int count, char** args) {
    if (!vtest::check("the folder of the source as an argument", count > 1)) return vtest::finish("bodywordstest");
    vhlang::load(args[1]);
    for (const int language : {1, 2}) {
        vhlang::current() = language;
        for (const char* what : {"the ped lookup", "the entity lookup", "the body setter"}) {
            const std::string english = std::string("Body shape: locked - a fault in ") + what + " - switched off for this session", said = vhlang::tr(english);
            vtest::check(std::string(vhlang::kCode[language]) + ": a fault in " + what,
                         said != english && said.find(" the ") == std::string::npos && said.find("setter") == std::string::npos && said.find("lookup") == std::string::npos, said);
        }
    }
    return vtest::finish("bodywordstest");
}
