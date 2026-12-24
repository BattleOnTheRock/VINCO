// What Courier jobs, Taxi fares, Partner, Street race and City rhythm put together out of names and numbers, in German and Spanish: it has to be found in the
// tables of lang/ as a whole. The words come out of the mods themselves, so a new kind of parcel, guest or place without a translation fails here.
//   modtextstest <source folder>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <regex>
#include <string>
#include <vector>

#include "../menu/lang.h"

namespace {
int failed = 0, checks = 0;
void check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) ++failed, std::printf("FAIL  %s\n", what.c_str());
}
std::string fileText(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::string all{std::istreambuf_iterator<char>(f), {}};
    check(!all.empty(), path + " can be read");
    return all;
}
using Words = std::vector<std::string>;
Words found(const std::string& text, const char* pattern) {  // the first group of every hit
    const std::regex re(pattern);
    Words out;
    for (std::sregex_iterator i(text.begin(), text.end(), re), end; i != end; ++i) out.push_back((*i)[1]);
    return out;
}
Words names(const std::string& path) {  // the first column of a table with name|...
    Words out;
    std::ifstream f(path);
    for (std::string line; std::getline(f, line);)
        if (const size_t bar = line.find('|'); !line.empty() && line[0] != '#' && bar != std::string::npos) out.push_back(line.substr(0, bar));
    check(!out.empty(), path + " has names");
    return out;
}
std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return s;
}
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// ENGLISH as a player sees it. KEPT: numbers and names that must still be in it, the names in the player's language where there is one. GONE: English words.
void translated(const std::string& english, const Words& kept, const Words& gone) {
    const std::string& got = vhlang::tr(english);
    const std::string at = std::string(vhlang::kCode[vhlang::current()]) + ": \"" + english + "\" => \"" + got + "\"";
    check(got != english, at + ": no translation");
    for (const std::string& k : kept) check(has(got, vhlang::tr(k)), at + ": \"" + vhlang::tr(k) + "\" is missing");
    for (const std::string& g : gone) check(!has(got, g), at + ": \"" + g + "\" is English");
}

void courier(const std::string& mods) {
    const std::string lua = fileText(mods + "/courier/main.lua");
    check(has(lua, R"("Courier: %s%s parcel for %s, %s away - $%d within %d:%02d")") && has(lua, R"("stop %d of %d, ")"), "Courier jobs says it as this test does");
    const Words kinds = found(lua, R"re(\{name = "([^"]+)", pay)re");
    check(kinds.size() >= 4, "the kinds of parcels");
    Words goals = names(mods + "/courier/goals.txt");
    for (const char* other : {"your waypoint", "someone in the street"}) {
        check(has(lua, '"' + std::string(other) + '"'), std::string("Courier jobs says \"") + other + "\"");
        goals.push_back(other);
    }
    for (const std::string& kind : kinds)
        for (const std::string& goal : goals)
            for (const char* far : {"1.2 km", "823 m", "2.4 mi", "315 yd"})
                for (const char* stop : {"", "stop 2 of 3, "}) {
                    Words kept{goal, lower(kind), "$", "423", "5:07", std::string(far).substr(0, std::string(far).find(' '))};
                    if (*stop) kept.push_back("stop 2 of 3");
                    translated(std::string("Courier: ") + stop + lower(kind) + " parcel for " + goal + ", " + far + " away - $423 within 5:07", kept, {"parcel", "away", "within", "stop"});
                }
}
void taxi(const std::string& mods) {
    const std::string lua = fileText(mods + "/taxi/main.lua");
    check(has(lua, R"("Taxi: \"" .. mood.line .. "\" %s, $%d%s")") && has(lua, R"(" - first past ")"), "Taxi fares says it as this test does");
    const Words lines = found(lua, R"re(\{line = "([^"]+)")re");
    check(lines.size() >= 7, "the kinds of guests");
    Words goals = names(mods + "/taxi/goals.txt");
    goals.push_back("a street I will show you");
    for (const std::string& line : lines) {
        const size_t gap = line.find("%s");
        if (gap == std::string::npos) { check(false, "a guest names the goal: " + line); continue; }
        const bool tour = has(line, "Show me the city");
        for (const std::string& goal : goals)
            for (const char* far : {"2.0 km", "823 m", "1.1 mi"})
                for (const std::string& past : tour ? Words{"", "the casino", "the Sherman, Vice Beach"} : Words{""}) {
                    std::string text = "Taxi: \"" + line.substr(0, gap) + goal + line.substr(gap + 2) + "\" " + far + ", $1250";
                    Words kept{goal, far, "$", "1250"}, gone;
                    if (!past.empty()) text += " - first past " + past, kept.push_back(past), gone.push_back("first past");
                    for (const std::string& piece : {line.substr(0, gap), line.substr(gap + 2)})
                        if (piece.size() > 3) gone.push_back(piece);
                    translated(text, kept, gone);
                }
    }
    check(has(lua, R"("$%d, destination: %s")"), "the row Fare says it as this test does");
    for (const std::string& goal : goals) translated("$85, destination: " + goal, {goal, "$85"}, {"destination"});
}
void partner(const std::string& mods) {
    const std::string lua = fileText(mods + "/partner/main.lua");
    const size_t from = lua.find("page:status(\"With you\""), to = lua.find("\nend)", from);
    if (from == std::string::npos) return check(false, "Partner has a row With you");
    const Words states = found(lua.substr(from, to - from), R"re("(, [a-z ]+)")re");
    check(states.size() == 5, "what a partner does");
    for (const std::string& state : states)
        for (const char* name : {"Partner", "Rosa", "Big Joe"}) translated(name + state, {name}, {state});
}
void streetRace(const std::string& mods) {
    const std::string lua = fileText(mods + "/better-life/parts/street-race/main.lua");
    const Words lines = found(lua, R"re("(Street race: %s in %s[.,] ?(?:place|New|Your)[^"]*)")re");
    check(lines.size() == 12, "the results of a race");
    check(has(lua, R"(" $" .. amount)") && has(lua, "k.def.text():lower()"), "Street race puts the prizes together as this test does");
    const std::string prizes = "time $1000, first place $4500, reach 81 mph $250, 10 s above 80 kph $250, drift for 3 s in all $250, no crash $250, lead at half way $250";
    for (const std::string& line : lines)
        for (const char* track : {"Harbour", "Track 3"}) {
            std::string text;
            Words kept{track, "1:02.35"}, values{track, "1:02.35"};
            if (has(line, "place")) values.insert(values.end(), {"2", "6"});
            if (has(line, "Your best")) values.push_back("0:58.10"), kept.push_back("0:58.10");
            if (has(line, "You win")) values.insert(values.end(), {"7000", prizes}), kept.push_back("7000"), kept.push_back("4500");
            size_t used = 0;
            for (size_t i = 0; i < line.size(); ++i)
                if (line[i] == '%' && used < values.size()) text += values[used++], ++i;
                else text += line[i];
            check(used == values.size() && !has(text, "%"), "every place is filled: " + text);
            translated(text, kept, {"race", "place", "best", "You win", "prize", "time", "reach", "above", "crash", "drift for", "half"});
        }
    const Words tasks{"Reach 130 kph", "10 s above 49 mph", "Drift for 3 s in all", "No crash", "Lead at half way"};
    for (const std::string& a : tasks)
        for (const char* mark : {"", " (done)", " (missed)"})
            for (const std::string& b : tasks) {
                if (a == b) continue;
                translated(a + mark + "  ·  " + b + " (done)", {}, {"Reach", "above", "Drift for", "crash", "Lead", "done", "missed"});
            }
    translated("10 s above 49 mph 3/10  ·  Drift for 3 s in all 1.2/3", {"3/10", "1.2/3"}, {"above", "in all"});
    translated("P2/3   0:30.00   CP 3/10   LAP 1/2", {"2/3", "0:30.00", "3/10", "1/2"}, {"LAP", "CP"});
    translated("0:30.00   CP 3/10", {"0:30.00", "3/10"}, {"CP"});
    translated("Limit: 0:30.00 left", {"0:30.00"}, {"Limit:", "left"});
}
void cityRhythm(const std::string& mods) {
    const std::string at = mods + "/better-life/parts/city-rhythm/", lua = fileText(at + "main.lua");
    check(has(lua, R"L((area or "no named area") .. " (" .. KIND[kind] .. ")")L"), "City rhythm says it as this test does");
    const size_t from = lua.find("local KIND = {"), to = lua.find('}', from);
    if (from == std::string::npos) return check(false, "City rhythm has a list KIND");
    const Words kinds = found(lua.substr(from, to - from), R"re(= "([^"]+)")re");
    check(kinds.size() == 5, "the kinds of places");
    Words places = names(at + "districts.txt");
    for (const std::string& mall : names(at + "malls.txt")) places.push_back(mall);
    places.push_back("no named area");
    for (const std::string& place : places)
        for (const std::string& kind : kinds) translated(place + " (" + kind + ")", {place}, {"(" + kind + ")", "no named area"});
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::printf("modtextstest <source folder>\n"), 2;
    const std::string source = argv[1], mods = source + "/mods-builtin/scripts";
    vhlang::load(source);
    for (int lang = vhlang::DE; lang < vhlang::kCount; ++lang) {
        vhlang::current() = lang;
        check(vhlang::entries(lang) > 1000, "the table is there");
        courier(mods), taxi(mods), partner(mods), streetRace(mods), cityRhythm(mods);
        translated("Cruise control: the engine stopped", {"the engine stopped"}, {"engine"});
        for (const char* text : {"Courier: express parcel for the zoo on Waxman Island, 1.2 km away - $300 within 2:05", "Taxi: \"Show me the city, then the Y Hotel.\" 2.0 km, $150 - first past the casino", "Ocean Beach (nightlife)"})
            std::printf("%s  %s\n", vhlang::kCode[lang], vhlang::tr(std::string(text)).c_str());
    }
    std::printf("modtextstest: %s (%d checks, %d failed)\n", failed ? "FAIL" : "PASS", checks, failed);
    return failed != 0;
}
