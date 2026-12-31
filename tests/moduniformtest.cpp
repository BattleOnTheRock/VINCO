// The uniform a mod put on comes off when that mod is off (menu/mod_uniform.h). No game.
#include "../menu/mod_uniform.h"

#include <vector>

#include "support/check.h"

int main() {
    vhuniform::OfMod u;
    bool modOn = true, worn = false;
    std::vector<std::string> answers;  // of the next tries to take it off: "" is a yes
    int tries = 0;
    const auto step = [&](uint64_t now) {
        return u.step(worn, now, [&](const std::string& folder) { return folder == "police-duty" && modOn; }, [&](std::string* why) {
            ++tries;
            *why = answers.empty() ? "" : answers.front();
            if (!answers.empty()) answers.erase(answers.begin());
            if (why->empty()) worn = false;
            return why->empty();
        });
    };
    check("no uniform of a mod: nothing", step(1000).empty() && tries == 0);
    worn = true, u.by("police-duty");
    check("the mod runs: it stays on", step(2000).empty() && step(2500).empty() && step(3000).empty() && tries == 0 && worn);
    modOn = false;
    answers = {"busy: something goes on or comes off right now", "busy: something goes on or comes off right now"};
    check("the mod is off, the wardrobe busy: tried, and nothing said", step(4000).empty() && tries == 1 && worn);
    check("not again within the same second", step(4500).empty() && tries == 1);
    check("again a second later, still busy", step(5000).empty() && tries == 2 && worn);
    check("then it comes off, and the log says for whom", step(6000) == "uniform: the mod police-duty that put it on is off: taken off" && tries == 3 && !worn);
    check("and that was it", step(7000).empty() && step(8000).empty() && tries == 3 && u.folder.empty());

    worn = true, u.by("city-jobs"), modOn = false, answers = {"it is off already"};
    check("a no that is no 'busy' ends it, with its reason", step(10000) == "uniform: the mod city-jobs that put it on is off: not taken off, it is off already" && step(11000).empty() && tries == 4);

    worn = true, u.by("police-duty"), modOn = true;
    step(20000);
    worn = false;  // the mod took it off itself when it stopped
    modOn = false;
    check("taken off by the mod itself: nobody is looked after any more", step(21000).empty() && tries == 4 && u.folder.empty());
    worn = true;  // another mod's uniform, put on without a name (an older host): never taken off by a guess
    check("a uniform nobody put their name to stays", step(22000).empty() && step(23000).empty() && tries == 4);
    return vtest::finish("moduniformtest");
}
