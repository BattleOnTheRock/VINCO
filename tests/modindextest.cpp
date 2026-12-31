// Tests the mod library's index (menu/mod_index.h): manifests, one-line texts, categories, marks, search and filter,
// bundles and their parts, the user's file, sets and the export. No game, no menu.
// With the source folder as its argument it also reads the built-in mods as they are shipped.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "../menu/mod_index.h"
#include "../menu/key_names.h"
#include "../menu/mod_text.h"

static int g_pass = 0, g_fail = 0;
static void check(const char* what, bool ok) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
}
static std::string readAll(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

static void smallTexts() {
    using namespace vhmods;
    // ---- manifests: what authors write that is not in ours
    const auto m = parseManifest("name = Chaos  # what the menu shows\ndefault = off\t; until somebody wants it\npermissions = none # nothing\n"
                                 "summary = a = b, c#d and e;f\ncolour=#ff0000\nempty =\nonly a note = # nothing\nversion = 1.0.0\nversion = 1.1.0\n no equals sign\n");
    check("manifest: what follows a blank and # or ; behind a value is a note", m.at("name") == "Chaos" && m.at("default") == "off" && m.at("permissions") == "none");
    check("manifest: = and marks inside a value stay", m.at("summary") == "a = b, c#d and e;f" && m.at("colour") == "#ff0000");
    check("manifest: a value may be empty, also with a note behind it", m.at("empty").empty() && m.at("only a note").empty());
    check("manifest: of two equal keys the later one wins, a line without = is none", m.at("version") == "1.1.0" && m.size() == 8);
    check("manifest: nothing in it", parseManifest("").empty() && parseManifest("\xEF\xBB\xBF").empty() && parseManifest("\r\n = \r\n;a=b").empty());
    check("manifest: the mark of UTF-8 goes in front of a note too", parseManifest("\xEF\xBB\xBF# a=b\nc=d").size() == 1);
    // ---- lines and lists
    check("lines: both line ends, empty ones stay, no line behind the last end",
          lines("a\r\n\nb\n") == std::vector<std::string>({"a", "", "b"}) && lines("").empty() && lines("\n").size() == 1 && lines("x") == std::vector<std::string>({"x"}));
    check("lines: only the three bytes of the mark go, and only at the start",
          lines("\xEF\xBB\xBF\xEF\xBC\x81\n\xEF\xBB\xBFz") == std::vector<std::string>({"\xEF\xBC\x81", "\xEF\xBB\xBFz"}));
    check("lines: one CR belongs to the end, the others stay; the mark alone is no line",
          lines("a\r\r\nb\rc\r") == std::vector<std::string>({"a\r", "b\rc"}) && lines("\xEF\xBB\xBF").empty() && lines("\n\n") == std::vector<std::string>({"", ""}));
    check("list: empty parts go, any sign between", splitList(" a ,, b,").size() == 2 && splitList("").empty() && splitList("x|y z|", '|') == std::vector<std::string>({"x", "y z"}));
    check("texts: trimmed and made small", trim(" \t a b\r\n") == "a b" && trim(" \n").empty() && lower("ABZ \xC3\x96[") == "abz \xC3\x96[");
    // ---- guides
    std::vector<std::string> steps;
    std::string title = "The mod's name";
    check("guide: title, notes and empty lines", guideSteps("\xEF\xBB\xBFTitle:  Taxi fares \r\n# a note\n\ndo car: Get in.  \n Drive.\n", &title, &steps) &&
                                                     title == "Taxi fares" && steps == std::vector<std::string>({"do car: Get in.", "Drive."}));
    title = "Kept";
    check("guide: a line that starts with the byte EF keeps its first sign", guideSteps("\xEF\xBC\x81 Watch out\n\xEF\xBC\x88two\n", &title, &steps) && title == "Kept" &&
                                                                                 steps == std::vector<std::string>({"\xEF\xBC\x81 Watch out", "\xEF\xBC\x88two"}));
    std::string many;
    for (int i = 0; i < 50; ++i) many += "step\n";
    check("guide: forty steps at most", guideSteps(many, &title, &steps) && steps.size() == 40);
    check("guide: none", !guideSteps("title: only\n# x\n", &title, &steps) && steps.empty() && !guideSteps("", nullptr, &steps));
    // ---- versions
    uint32_t v = 7;
    check("version: three numbers of one byte", parseVersion("1.2.3", &v) && v == 0x010203 && parseVersion("0.12.0", &v) && v == 0x000C00 && parseVersion("255.255.255", &v) && v == 0xFFFFFF);
    v = 7;
    bool none = true;
    for (const char* text : {"", "1", "1.0", "1.0.", "1.0.0.0", "1.0.256", "1.0.1000", "v1.0.0", "1.0.0b", " 1.0.0", "1..0", "-1.0.0", "1,0,0"}) none = none && !parseVersion(text, &v) && v == 7;
    check("version: everything else is none, and changes nothing", none);
    check("version: as a text", versionText(0x010203) == "1.2.3" && versionText(0x000C00) == "0.12.0");
    check("json: signs below a blank, and bytes of other languages as they are", jsonString(std::string("\x01\x1f\r\t/\x7f\0", 7) + "\xC3\xB6") == "\"\\u0001\\u001f\\r\\t/\x7f\\u0000\xC3\xB6\"");
    check("json: backspace and form feed in their short form", jsonString("\b\f") == "\"\\b\\f\"" && jsonString("") == "\"\"");
    // ---- names of keys
    using namespace vhkeyname;
    check("keys: letters and digits", codeOf("k") == 'K' && codeOf("Z") == 'Z' && codeOf("0") == '0' && codeOf("9") == '9');
    check("keys: F1 to F24, with a zero in front too", codeOf("F1") == 0x70 && codeOf("f7") == 0x76 && codeOf("F07") == 0x76 && codeOf("F24") == 0x87 && !codeOf("F25") && !codeOf("F0") &&
                                                           !codeOf("F007") && codeOf("F") == 'F');
    check("keys: the number block", codeOf("NumPad0") == 0x60 && codeOf("numpad9") == 0x69 && !codeOf("numpad10") && codeOf("Multiply") == 0x6A && codeOf("add") == 0x6B && codeOf("SUBTRACT") == 0x6D &&
                                        codeOf("DIVIDE") == 0x6F && codeOf("DECIMAL") == 0x6E);
    check("keys: two names for one key", codeOf("RETURN") == 0x0D && codeOf("enter") == 0x0D && codeOf("PRIOR") == 0x21 && codeOf("PageUp") == 0x21 && codeOf("NEXT") == 0x22 && codeOf("PAGEDOWN") == 0x22);
    check("keys: the others", codeOf("ESCAPE") == 0x1B && codeOf("SPACE") == 0x20 && codeOf("TAB") == 0x09 && codeOf("BACK") == 0x08 && codeOf("INSERT") == 0x2D && codeOf("DELETE") == 0x2E &&
                                  codeOf("HOME") == 0x24 && codeOf("END") == 0x23 && codeOf("UP") == 0x26 && codeOf("DOWN") == 0x28 && codeOf("LEFT") == 0x25 && codeOf("RIGHT") == 0x27);
    check("keys: by number, 1 to 254", codeOf("0x5B") == 0x5B && codeOf("0XfE") == 0xFE && codeOf("0x01") == 1 && !codeOf("0x0") && !codeOf("0xFF") && !codeOf("0x") && !codeOf("0x5G") && !codeOf("0x100000000000000"));
    check("keys: no other name", !codeOf("") && !codeOf(" F7") && !codeOf("F7 ") && !codeOf("banana") && !codeOf("#") && !codeOf("91"));
    int caps = 0;
    for (int code = 0; code < 256; ++code) caps += capOf(code) != nullptr;
    check("keys: twenty caps have a name of ours", caps == 20 && std::string(capOf(0x65)) == "Num 5" && std::string(capOf(0x6E)) == "Num ." && std::string(capOf(0x21)) == "Page Up" &&
                                                       std::string(capOf(0x22)) == "Page Down" && std::string(capOf(0x2E)) == "Delete" && !capOf('K') && !capOf(0x0D));
}

int main(int argc, char** argv) {
    using namespace vhmods;
    smallTexts();

    // ---- manifests and texts
    const auto m = parseManifest("\xEF\xBB\xBFid = taxi\r\nName = Taxi fares\n# a note\n; another\nsummary = Drive people. And more.\n"
                                 "permissions = natives, spawn , cash\nbroken line\n=nokey\n");
    check("manifest: keys in lower case, values trimmed, notes and broken lines skipped",
          m.size() == 4 && m.at("id") == "taxi" && m.at("name") == "Taxi fares" && m.at("summary") == "Drive people. And more.");
    check("small texts: the menu's one set of helpers, not a second one", &vhmods::lower == &textcore::lower && &vhmods::splitList == &textcore::splitList && trim("\t a \r\n") == "a");
    check("list: split and trimmed", splitList(m.at("permissions")) == std::vector<std::string>({"natives", "spawn", "cash"}));
    check("first sentence", firstSentence("Drive people around. Everything else.") == "Drive people around." &&
                                firstSentence("No full stop") == "No full stop" && firstSentence("  ") == "");
    check("first sentence: a long one is cut between characters",
          firstSentence(std::string(200, 'a'), 20) == std::string(20, 'a') + "..." &&
              firstSentence("Gr\xC3\xB6\xC3\x9F" "e und mehr und mehr", 3) == "Gr..." &&
              firstSentence("Gr\xC3\xB6\xC3\x9F" "e und mehr und mehr", 4) == "Gr\xC3\xB6...");
    const std::string guide = "title: Taxi fares\n# note\n\ndo car: Get into *any* car. One without dents earns more.\nSecond step.\n";
    check("guide: the first step's first sentence, without marks", guideSummary(guide) == "Get into any car.");
    check("guide: none", guideSummary("title: Only a title\n").empty() && guideSummary("").empty());
    check("letters", letters("Taxi fares") == "TF" && letters("Chaos") == "CH" && letters("better-life") == "BL" &&
                         letters("") == "?" && letters("9 lives") == "9L");

    // ---- no private path leaves the computer
    check("paths: a Lua error keeps the mod's file only",
          scrubPaths("C:\\Users\\Some One\\Desktop\\game\\mods\\scripts\\taxi\\main.lua:12: attempt to call nil") ==
              "scripts\\taxi\\main.lua:12: attempt to call nil");
    check("paths: without a scripts folder only the file name stays",
          scrubPaths("cannot open D:/Games/Private Name/notes.txt (no such file)") == "cannot open notes.txt (no such file)");
    check("paths: two in one text, and text without a path is left alone",
          scrubPaths("a C:\\x\\scripts\\a\\main.lua:1: b\nE:\\y\\z.lua:2: c") == "a scripts\\a\\main.lua:1: b\nz.lua:2: c" &&
              scrubPaths("ratio 16:9, time 12:30") == "ratio 16:9, time 12:30");
    check("json: quotes, backslashes and line breaks", jsonString("a\"b\\c\nd") == "\"a\\\"b\\\\c\\nd\"");

    // ---- categories
    check("category: our table", categoryOf("taxi", "", true) == "Jobs" && categoryOf("better-life", "", true) == "Bundles" &&
                                     categoryOf("photo-mode", "", true) == "Tools");
    check("category: the manifest's wins when it is one of ours", categoryOf("taxi", "world", true) == "World" &&
                                                                      categoryOf("taxi", "Nonsense", true) == "Jobs");
    check("category: unknown mods", categoryOf("new-one", "", true) == "More" && categoryOf("theirs", "", false) == "From others");
    check("category: a bundle's areas", categoryOfArea("Your life") == "Life" && categoryOfArea("The city") == "World" &&
                                            categoryOfArea("Driving") == "Driving" && categoryOfArea("On the screen") == "Displays" &&
                                            categoryOfArea("For testers") == "Tools");

    // ---- entries
    Source taxi;
    taxi.folder = "taxi", taxi.name = "Taxi fares", taxi.version = "0.3.1", taxi.author = "VINC\xC3\x98";
    taxi.manifest = "id = taxi\npermissions = natives, spawn, cash\n", taxi.guide = guide;
    taxi.switchedOff = true, taxi.offByDefault = true, taxi.permsDeclared = true, taxi.perms = {"natives", "spawn", "cash"};
    Entry e = makeEntry(taxi, false);
    check("entry: a built-in mod gets the launch assistant's line and its three steps",
          e.builtIn && e.summary == "Drive people around the city and get paid." && e.how.size() == 3 && e.category == "Jobs");
    check("entry: spawning off is a need, and the row is marked", e.needsLabs && e.needs.size() == 1 && markOf(e) == M_NEEDS_LABS && !e.failed);
    {
        Entry b = e;
        b.bundle = true, b.on = true;
        check("entry: a bundle keeps its own mark, and needing Labs is no problem for it", markOf(b) == M_BUNDLE && !problem(b));
        b.bundle = false;
        check("entry: a running mod that needs Labs is a problem", problem(b));
    }
    check("entry: with spawning on there is no need and no mark", !makeEntry(taxi, true).needsLabs && markOf(makeEntry(taxi, true)) == M_NONE);
    taxi.manifest += "summary = Paid rides. With more text.\nstatus = Confirmed\ncategory = driving\nneeds = labs-spawn, a car\n";
    e = makeEntry(taxi, true);
    check("entry: the manifest's own summary, status, category and needs",
          e.summary == "Paid rides." && e.maturity == "confirmed" && e.category == "Driving" && e.needs == std::vector<std::string>({"a car"}) &&
              markOf(e) == M_CONFIRMED);
    Source theirs;
    theirs.folder = "their-mod", theirs.name = "", theirs.guide = "title: X\nIt does a thing. More.\n";
    theirs.error = "C:\\Users\\Me\\mods\\scripts\\their-mod\\main.lua:3: boom";
    e = makeEntry(theirs, false);
    check("entry: a mod of somebody else that failed",
          !e.builtIn && e.name == "their-mod" && e.summary == "It does a thing." && e.category == "From others" && e.failed &&
              markOf(e) == M_ERROR && !e.needsLabs && problem(e));
    theirs.switchedOff = true;
    check("entry: switched off is not failed", !makeEntry(theirs, false).failed);
    check("marks: one word each", std::string(markText(M_ERROR)) == "Error" && std::string(markText(M_BUNDLE)) == "Bundle" &&
                                      std::string(markText(M_NONE)).empty());

    // ---- search and filter
    std::vector<Entry> all;
    const auto add = [&](const char* folder, const char* name, const char* category, bool on, bool builtIn = true) {
        Entry x;
        x.key = x.folder = folder, x.name = name, x.category = category, x.on = on, x.switchedOff = !on, x.builtIn = builtIn;
        all.push_back(x);
    };
    add("taxi", "Taxi fares", "Jobs", true);
    add("better-life", "Better Life", "Bundles", true);
    add("chaos", "Chaos", "World", false);
    add("courier", "Courier", "Jobs", false);
    add("theirs", "Zebra tool", "From others", true, false);
    all[1].bundle = true, all[2].favourite = true, all[4].failed = true, all[4].on = false;
    all[0].summary = "Drive people around the city and get paid.";
    check("search: every word must be found, in name, summary, category or folder",
          matches(all[0], "taxi") && matches(all[0], "PAID drive") && matches(all[0], "jobs") && !matches(all[0], "taxi dog") && matches(all[0], ""));
    {
        Entry x;
        x.name = "Stra\xC3\x9F" "enrennen \xC3\x9C" "bung";
        check("search: letters beyond a to z, large or small, with their marks or without", matches(x, "\xC3\xBC" "bung") && matches(x, "\xC3\x9C" "BUNG stra\xC3\x9F" "e") && matches(x, "ubung strasse") && !matches(x, "\xC3\xB6" "bung"));
    }
    check("filter: bundles first, then categories in our order, then names",
          filter(all, V_ALL, O_ANY, "", "") == std::vector<int>({1, 3, 0, 2, 4}));
    check("filter: switched on, favourites, problems", filter(all, V_ON, O_ANY, "", "") == std::vector<int>({1, 0}) &&
                                                           filter(all, V_FAVOURITES, O_ANY, "", "") == std::vector<int>({2}) &&
                                                           filter(all, V_PROBLEMS, O_ANY, "", "") == std::vector<int>({4}));
    check("filter: origin, category and search together",
          filter(all, V_ALL, O_OTHERS, "", "") == std::vector<int>({4}) && filter(all, V_ALL, O_BUILT_IN, "Jobs", "") == std::vector<int>({3, 0}) &&
              filter(all, V_ALL, O_ANY, "Jobs", "cour") == std::vector<int>({3}) && filter(all, V_ALL, O_ANY, "", "nothing-like-it").empty());
    check("filter: switched off is what neither runs nor waits nor failed", filter(all, V_OFF, O_ANY, "", "").size() == static_cast<size_t>(std::count_if(all.begin(), all.end(), [](const Entry& e) { return !e.on && !e.waits && !e.failed; })));
    {
        std::vector<int> rows{1, 3, 0, 2, 4}, same = rows;
        sorted(all, BY_CATEGORY, same);
        sorted(all, BY_FAVOURITE, rows);
        check("order: by category stays, favourites first", same == std::vector<int>({1, 3, 0, 2, 4}) && rows == std::vector<int>({2, 1, 3, 0, 4}));
        Library look;
        look.classic = look.grid = true, look.sort = BY_NAME;
        const Library back = parseLibrary(writeLibrary(look));
        check("the look of the page is kept", back.classic && back.grid && back.sort == BY_NAME && !parseLibrary("sort=9\n").sort && !parseLibrary("single=1\n").classic);
    }
    check("counts per view", countIn(all, V_ALL) == 5 && countIn(all, V_ON) == 2 && countIn(all, V_FAVOURITES) == 1 && countIn(all, V_PROBLEMS) == 1);

    // ---- pages and bundles
    std::vector<Row> rows;
    const auto row = [&](int kind, const char* label, const char* help = "", int link = -1, bool on = false) {
        Row r;
        r.kind = kind, r.label = label, r.help = help, r.link = link, r.on = on;
        rows.push_back(r);
    };
    row(R_SECTION, "Your life now");
    row(R_STATUS, "Body");
    row(R_SECTION, "Quick start");
    row(R_ACTION, "Everyday life", "The displays and more.");
    row(R_LINK, "Check the game", "", 9);
    row(R_INFO, "Each part has its own switch.");
    row(R_SECTION, "Your life");
    row(R_TOGGLE, "Needs", "Hunger, thirst and sleep.", -1, true);
    row(R_LINK, "Settings: Needs", "", 2);
    row(R_LINK, "Settings: Food", "", 3);
    row(R_TOGGLE, "Injuries", "Wounds where you were hit.");
    row(R_SECTION, "Driving");
    row(R_TOGGLE, "Cruise control", "Holds your speed.", -1, true);
    row(R_LINK, "Settings: Cruise control", "", 4);
    row(R_TOGGLE, "Car care", "Fuel and wear.");
    row(R_SECTION, "For testers (advanced)");
    row(R_TOGGLE, "Probe", "Reads values.");
    const Bundle b = bundleOf(rows);
    check("bundle: areas are the sections that hold only parts", b.any() && b.areas.size() == 2 && b.areas[0].name == "Your life" &&
                                                                     b.areas[1].name == "Driving" && b.parts.size() == 4);
    check("bundle: a part has its switch, its text and its pages",
          b.parts[0].name == "Needs" && b.parts[0].on && b.parts[0].item == 7 && b.parts[0].pages == std::vector<int>({2, 3}) &&
              b.parts[1].name == "Injuries" && b.parts[1].pages.empty() && b.parts[2].area == "Driving" && b.partsOn() == 2);
    check("bundle: the other sections stay sections", b.general.size() == 3 && b.general[0].title == "Your life now" &&
                                                          b.general[1].rows == std::vector<int>({3, 4, 5}) && b.general[2].quiet);
    rows.resize(6);
    const Bundle plain = bundleOf(rows);
    check("bundle: a page without parts is a page", !plain.any() && plain.parts.empty() && plain.general.size() == 2);
    const auto groups = groupsOf({{R_ACTION, "Start"}, {R_SECTION, "Advanced"}, {R_SLIDER, "Power"}});
    check("groups: rows before the first heading, and quiet headings", groups.size() == 2 && groups[0].header == -1 && groups[0].rows.size() == 1 &&
                                                                           !groups[0].quiet && groups[1].quiet && groups[1].title == "Advanced");
    {  // the sum the mod library keeps a page's sections by: whatever groupsOf and settingsLink read changes it, nothing else does
        const auto sumOf = [](const std::vector<Row>& page) {
            ShapeSum s;
            for (const Row& r : page) s.row(r.kind, r.label);
            return s.value;
        };
        const auto sections = [](const std::vector<Row>& page) {
            std::string all;
            for (const Group& g : groupsOf(page)) {
                all += g.title + "[" + std::to_string(g.header) + (g.quiet ? "q" : "") + ":";
                for (int i : g.rows) all += std::to_string(i) + (settingsLink(page[static_cast<size_t>(i)]) ? "s" : "") + ",";
                all += "]";
            }
            return all;
        };
        std::vector<Row> page = {{R_ACTION, "Start"}, {R_SECTION, "Advanced"}, {R_SLIDER, "Power"}, {R_LINK, "Settings: Needs"}, {R_TOGGLE, "Needs"}};
        const uint64_t first = sumOf(page);
        const std::string shape = sections(page);
        std::vector<Row> other = page;
        other[4].on = true, other[4].part = true, other[2].help = "How strong", other[3].link = 3;
        check("shape sum: a switch, a help text and a link's page do not change it, nor the sections", sumOf(other) == first && sections(other) == shape);
        int changed = 0, tried = 0;
        const auto differs = [&](std::vector<Row> p) { ++tried, changed += sumOf(p) != first && sections(p) != shape; };
        other = page, other[1].label = "Basics", differs(other);          // a heading with another name, and not quiet any more
        other = page, other[1].kind = R_INFO, differs(other);             // a heading became a line of text
        other = page, other[3].label = "Open: Needs", differs(other);     // not the settings of a part any more
        other = page, other[3].kind = R_ACTION, differs(other);
        other = page, std::swap(other[0], other[1]), differs(other);      // the same rows in another order
        other = page, other.pop_back(), differs(other);
        other = page, other.push_back({R_INFO, ""}), differs(other);
        check("shape sum: a kind, a label, the order or the number of rows changes it, as it changes the sections", changed == tried && tried == 7);
        other = {{R_INFO, "ab"}, {R_INFO, "c"}};
        const uint64_t ab = sumOf(other);
        other = {{R_INFO, "a"}, {R_INFO, "bc"}};
        check("shape sum: where one label ends counts", sumOf(other) != ab && sumOf({}) != sumOf({{R_ACTION, ""}}));
    }
    const char* lua = "local x = 1\nlocal PARTS = {\n  {area = \"Your life\"},\n  {id = \"needs\", name = \"Needs\", on = false,\n"
                      "   about = \"Hunger, \\\"thirst\\\" and sleep.\"},\n  {id = \"home\", name = \"Home and sleep\", on = false, replaces = {\"Sleep\"},\n"
                      "   about = \"Homes.\"},\n  {area = \"Driving\"},\n  {id = \"a\", name = \"A\", grid = \"no\", about = \"One.\"},\n"
                      "  {id = \"b\", name = \"B\", about = \"Two.\"},\n}\nlocal STYLES = {\n  {name = \"Only the displays\", about = \"x\"},\n}\n";
    const Bundle off = parseBundleLua(lua);
    check("bundle off: areas and parts from the mod's own table",
          off.any() && off.areas.size() == 2 && off.parts.size() == 4 && off.parts[0].name == "Needs" &&
              off.parts[0].about == "Hunger, \"thirst\" and sleep." && off.parts[1].area == "Your life" && off.parts[2].area == "Driving" &&
              off.parts[2].about == "One." && off.areas[1].parts == std::vector<int>({2, 3}));
    check("bundle off: a mod without that table is no bundle", !parseBundleLua("vh.page('x')").any());
    const Bundle small = parseBundleLua("vh.bundle{title = \"Small\",\n  {id = \"clock\", name = \"Play time\", on = true, about = \"Shows it.\"},\n}\n");
    check("bundle off: vh.bundle says it, so one part is enough", small.said && small.any() && small.parts.size() == 1 && small.parts[0].name == "Play time");
    {
        std::string more = lua;
        const std::string tail = "}\nlocal STYLES";
        more.insert(more.find(tail), "  {area = \"For testers\"},\n  {id = \"t\", name = \"Tester tools\", about = \"Three.\"},\n");
        const Bundle five = parseBundleLua(more);
        check("bundle off: a heading with one part is no area, as on the running mod's page", five.areas.size() == 2 && five.parts.size() == 4);
    }
    Entry host;
    host.folder = "better-life", host.name = "Better Life", host.builtIn = true, host.on = true;
    const auto parts = partEntries(host, b);
    check("parts as single mods: key, host, category, state",
          parts.size() == 4 && parts[0].key == "better-life/Needs" && parts[0].part && parts[0].hostName == "Better Life" &&
              parts[0].category == "Life" && parts[0].on && parts[0].item == 7 && parts[2].category == "Driving" && !parts[1].on);
    host.on = false;
    check("parts as single mods: a bundle that is off has no part running", !partEntries(host, b)[0].on && partEntries(host, b)[0].item == -1);

    // ---- the user's file
    Library lib;
    lib.single = true;
    lib.favourites = {"taxi", "better-life/Needs"};
    lib.folds["chaos|Advanced"] = false, lib.folds["taxi|For testers"] = true;
    lib.sets.push_back({"My = evening | set", {{"taxi", true}, {"chaos", false}, {"Night life, part 2", true}, {"a,b", false}}});  // a folder may have a comma in its name
    const Library back = parseLibrary(writeLibrary(lib));
    check("library file: written and read back the same",
          back.single && back.favourites == lib.favourites && back.folds == lib.folds && back.sets.size() == 1 && back.sets[0].mods == lib.sets[0].mods);
    // The marks of the file go out of the name of a set. Whether a blank or nothing stands in their place is not said here.
    const std::string name = back.sets.empty() ? std::string() : back.sets[0].name;
    check("library file: the name of a set stays readable, without marks and without blanks at its ends",
          name.rfind("My", 0) == 0 && name.find("evening") != std::string::npos && name.size() >= 12 && name.compare(name.size() - 3, 3, "set") == 0 &&
              name.find_first_of("|=,\r\n") == std::string::npos);
    check("library file: broken lines are skipped, and at most six sets are read",
          parseLibrary("nonsense\nset=|x:on\nset=a|b\nfavourite=\nfold=x\nsingle=0\n").sets.size() == 1 &&
              parseLibrary("set=a|x:on\nset=b|x:on\nset=c|x:on\nset=d|x:on\nset=e|x:on\nset=f|x:on\nset=g|x:on\n").sets.size() == kMaxSets);

    {  // the file as version 1.0.0 wrote it (its writeLibrary), here with the line ends an editor of Windows leaves
        const Library old = parseLibrary("# VINCO mod library: favourites, folded sections and saved sets (MODS > Library)\r\nsingle=1\r\nfavourite=better-life\r\n"
                                         "favourite=pet\r\nfold=better-life|For testers|0\r\nfold=pet|Advanced|1\r\nset=Evening|better-life:on,crew:off,pet:on\r\n"
                                         "set=My set 1 (2 mods on)|pet:on,taxi:on\r\n");
        check("library file of 1.0.0: the switch, the favourites and the folds", old.single && old.favourites == std::set<std::string>({"better-life", "pet"}) && old.folds.size() == 2 &&
                                                                                      !old.folds.at("better-life|For testers") && old.folds.at("pet|Advanced"));
        check("library file of 1.0.0: both sets with every mod", old.sets.size() == 2 && old.sets[0].name == "Evening" && old.sets[0].mods.size() == 3 && old.sets[0].mods.at("better-life") &&
                                                                     !old.sets[0].mods.at("crew") && old.sets[1].name == "My set 1 (2 mods on)" && old.sets[1].mods.size() == 2);
        const Library again = parseLibrary(writeLibrary(old));
        check("library file of 1.0.0: written by today's menu it says the same", again.single == old.single && again.favourites == old.favourites && again.folds == old.folds &&
                                                                                     again.sets.size() == 2 && again.sets[0].mods == old.sets[0].mods && again.sets[1].name == old.sets[1].name);
    }
    {  // a damaged file: whatever stands in it, the lines that are whole are read and nothing else comes out of it
        std::string wide = "\xFF\xFE";  // saved as "Unicode" by an editor: two bytes a letter
        for (const char c : std::string("single=1\r\nfavourite=pet\r\n")) wide += c, wide += '\0';
        const Library none = parseLibrary(wide);
        check("library file, damaged: one in UTF-16 has no line of ours", !none.single && none.favourites.empty() && none.sets.empty() && none.folds.empty());
        std::string torn = "favourite=pet\n";
        torn += std::string("fav\0urite=crew\nset=A\0|x:on\n", 27) + std::string(300000, 'x') + "\nset=Evening|pet:on,\nset=Cut|pet:o";  // zero bytes, a line without end, a file cut off
        torn += "\nfold=|1\nfold=a|b|\nsingle=2\nfavourite=taxi\n";
        const Library some = parseLibrary(torn);
        check("library file, damaged: the whole lines before and behind are read", some.favourites.count("pet") && some.favourites.count("taxi") && !some.single);
        bool evening = false, clean = true;
        for (const SavedSet& set : some.sets) {
            evening = evening || (set.name == "Evening" && set.mods.size() == 1 && set.mods.at("pet"));
            for (const auto& [folder, on] : set.mods) clean = clean && !folder.empty() && folder.find('\0') == std::string::npos;
        }
        check("library file, damaged: a set keeps the mods that are whole, a state that is cut off is none", evening && clean && some.sets.size() <= 3);
        check("library file, damaged: read and written again it is a file of ours", parseLibrary(writeLibrary(some)).favourites == some.favourites);
        check("library file: with the mark of UTF-8 in front every line is read, the first one too",
              parseLibrary("\xEF\xBB\xBFsingle=1\nfavourite=pet\n").single && parseLibrary("\xEF\xBB\xBFsingle=1\nfavourite=pet\n").favourites.count("pet"));
    }

    // ---- sets
    const auto ready = readyMadeSets(all);
    check("sets: the launch assistant's kinds of game, built-in mods only",
          ready.size() == 5 && ready[0].name == "More to do" && ready[0].mods.count("theirs") == 0 && ready[0].mods.at("taxi") &&
              !ready[0].mods.at("chaos") && ready[1].mods.at("chaos") && !ready[3].mods.at("taxi") && ready[3].readyMade);
    const auto changes = changesOf(ready[1].mods, all);  // Chaos: chaos on, taxi off, better-life off, courier stays off
    check("sets: only what differs is switched", changes.size() == 3 && changeSummary(changes) == "Switches on: Chaos. Switches off: Taxi fares, Better Life.");
    {  // the taxi waits for a file that another program holds, or an error has stopped it: it does not run, but its choice is on
        Source s;
        s.folder = s.name = "taxi", s.error = "main.lua is in use by another program";
        const std::vector<Entry> waits = {makeEntry(s, true)};
        s.switchedOff = true, s.error.clear();
        const std::vector<Entry> without = {makeEntry(s, true)};
        Source w;
        w.folder = w.name = "ferry", w.outside = w.asks = w.waits = true, w.error = "waits for your answer";
        const Entry asks = makeEntry(w, true);
        w.asks = false;
        const Entry other = makeEntry(w, true);
        check("waits: no error, a mark of its own, and a problem to look at", !other.failed && other.waits && markOf(other) == M_WAITS && problem(other) && other.error == "waits for your answer");
        check("asks: the question comes before the waiting", markOf(asks) == M_ASKS && !asks.failed && problem(asks));
        w.asks = w.switchedOff = true;
        check("asks: nothing is asked for a mod that is switched off", markOf(makeEntry(w, true)) != M_ASKS && !problem(makeEntry(w, true)));
        check("sets: a mod that is on but does not run is switched off", !waits[0].on && changeSummary(changesOf({{"taxi", false}}, waits)) == "Switches off: taxi.");
        check("sets: and tried again by a set that wants it on", changesOf({{"taxi", true}}, waits).size() == 1);
        check("sets: one that is switched off stays off, or goes on", changesOf({{"taxi", false}}, without).empty() && changesOf({{"taxi", true}}, without).size() == 1);
        check("sets: a set of one's own keeps the choice, not what runs just then", setOfNow(waits).at("taxi") && !setOfNow(without).at("taxi"));
        check("sets: used at once, it only tries the mod again that failed", changeSummary(changesOf(setOfNow(all), all)) == "Switches on: Zebra tool.");
    }
    check("sets: nothing to do says so", changeSummary({}).rfind("Nothing changes", 0) == 0);

    // ---- keys
    {  // a key the player gave to a row of the menu wants exactly its own Ctrl, Alt or Shift; a mod's key runs whatever is held
        const std::vector<KeyUse> uses = {{"Taxi", "Ask for a fare", 0x4B}, {"A key for a menu row", "God mode (Ctrl + K)", 0x4B, 1}, {"A key for a menu row", "Fix car (Alt + K)", 0x4B, 2},
                                          {"A key for a menu row", "Heal", 0x4C, 0}, {"Pet", "Call", 0x4D}};
        const auto met = keyClashes(uses);
        check("keys: a mod's key meets both keys of rows on it, and the two rows do not meet each other",
              met.size() == 2 && met[0].first.mod == "Taxi" && met[0].second.label == "God mode (Ctrl + K)" && met[1].first.mod == "Taxi" && met[1].second.label == "Fix car (Alt + K)");
        check("keys: two rows on the same key with the same keys held do meet", keyClashes({{"r", "a", 0x4B, 1}, {"r", "b", 0x4B, 1}}).size() == 1);
        check("keys: who else has a key: the mods, not the rows", usesOn(uses, 0x4B) == "Taxi > Ask for a fare" && usesOn(uses, 0x4C).empty() && usesOn(uses, 0).empty() && usesOn(uses, 0x4D) == "Pet > Call");
        check("keys: more than three are cut", usesOn({{"a", "1", 9}, {"b", "2", 9}, {"c", "3", 9}, {"d", "4", 9}}, 9) == "a > 1, b > 2, c > 3, ...");
    }
    const auto clashes = keyClashes({{"Taxi", "Ask for a fare", 0x68}, {"Pet", "Call", 0x68}, {"Chaos", "Start", 0}, {"Crew", "Call", 0}, {"A", "b", 0x69}});
    check("keys: the same key twice is found, rows without a key never clash",
          clashes.size() == 1 && clashes[0].first.mod == "Taxi" && clashes[0].second.mod == "Pet");

    // ---- export
    all[4].error = "C:\\Users\\Me\\mods\\scripts\\theirs\\main.lua:3: boom";
    auto withParts = all;
    host.on = true;
    for (const Entry& p : partEntries(all[1], b)) withParts.push_back(p);
    const std::string json = exportJson(withParts, "0.11.0");
    check("export: every mod once, parts inside their bundle, states and origin",
          json.find("\"id\": \"taxi\"") != std::string::npos && json.find("\"state\": \"error\"") != std::string::npos &&
              json.find("\"origin\": \"other\"") != std::string::npos && json.find("\"parts\": [{\"name\": \"Needs\"") != std::string::npos &&
              json.find("\"id\": \"better-life/Needs\"") == std::string::npos);
    check("export: no path of this computer", json.find("Users") == std::string::npos && json.find("scripts\\\\theirs\\\\main.lua:3: boom") != std::string::npos);

    // ---- the mods as they are shipped
    if (argc > 1) {
        const std::filesystem::path scripts = std::filesystem::path(argv[1]) / "mods-builtin" / "scripts";
        int mods = 0, withSummary = 0, withCategory = 0;
        std::string lacking;
        std::error_code ec;
        for (const auto& dir : std::filesystem::directory_iterator(scripts, ec)) {
            if (!dir.is_directory() || !std::filesystem::exists(dir.path() / "main.lua")) continue;
            Source s;
            s.folder = dir.path().filename().string();
            s.manifest = readAll(dir.path() / "manifest.ini");
            s.guide = readAll(dir.path() / "guide.txt");
            const auto mf = parseManifest(s.manifest);
            s.name = mf.count("name") ? mf.at("name") : s.folder;
            s.author = mf.count("author") ? mf.at("author") : "";
            s.offByDefault = mf.count("default") && mf.at("default") == "off";
            const Entry x = makeEntry(s, false);
            ++mods;
            withSummary += !x.summary.empty();
            withCategory += x.category != "More";
            if (x.summary.empty() || x.category == "More") lacking += " " + s.folder;
        }
        printf("shipped mods: %d, with a summary %d, with a category %d%s%s\n", mods, withSummary, withCategory,
               lacking.empty() ? "" : ", lacking:", lacking.c_str());
        check("shipped: the built-in mods are found", mods >= 16);
        check("shipped: each has its one line and its category", withSummary == mods && withCategory == mods);
        const Bundle life = parseBundleLua(readAll(scripts / "better-life" / "main.lua"));
        printf("better-life: %zu areas, %zu parts\n", life.areas.size(), life.parts.size());
        bool texts = !life.parts.empty();
        for (const Part& p : life.parts) texts = texts && !p.name.empty() && !p.about.empty() && !p.area.empty();
        check("shipped: Better Life's parts are read from its table while it is off", life.any() && life.areas.size() >= 4 && life.parts.size() >= 20);
        check("shipped: every part has a name, an area and a line about it", texts);
    }
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
