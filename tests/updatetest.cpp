// Tests the update check's parsing and version compare (menu/update_check.h). No network.
#include <cstdio>
#include <string>

#include "../menu/update_check.h"

static int g_pass = 0, g_fail = 0;
static void check(const char* what, bool ok) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
}

int main() {
    using namespace vhupdate;
    check("version: v prefix", versionNumber("v0.9.0") == 0x000900);
    check("version: two parts", versionNumber("0.10") == 0x000A00);
    check("version: suffix ignored", versionNumber("v1.2.3-beta.1") == 0x010203);
    check("version: 0.10.0 is above 0.9.5", versionNumber("0.10.0") > versionNumber("0.9.5"));
    check("version: not a version", versionNumber("latest") == -1 && versionNumber("") == -1);
    const std::string one = R"({"a": "x","tag_name" : "no","tag_name":"v1","draft":false,"count": 12 ,"last":true})";
    const auto of = [&](const char* key, size_t at = 0, size_t end = std::string::npos) { return field(one, at, end, key); };
    check("field: a text", of("tag_name") == "v1");
    check("field: blanks after the colon", of("a") == "x");
    check("field: a bare word up to the comma, a number, the last one", of("draft") == "false" && of("count") == "12" && of("last") == "true");
    check("field: a key that is not there", of("prerelease").empty() && field("", 0, 0, "a").empty() && field(one, 500, 900, "a").empty());
    check("field: the key stands before the place asked from", of("a", 5).empty());
    check("field: the quote closes behind the end", of("a", 0, 7).empty() && of("a", 0, 6).empty() && of("a", 0, 5).empty());
    const std::string json = R"([
 {"url":"x","author":{"login":"a","type":"User"},"tag_name":"v0.9.2-beta.1","name":"b","draft":false,"prerelease":true,
  "body":"mentions \"tag_name\": \"v9.9.9\" in text"},
 {"tag_name":"v0.9.1","draft":false,"prerelease":false,"body":""},
 {"tag_name":"v1.0.0","draft":true,"prerelease":false},
 {"tag_name":"v0.8.0","draft":false,"prerelease":false}
])";
    const auto list = parseReleases(json);
    check("parse: four releases, escaped text is not a key", list.size() == 4);
    check("parse: flags", list.size() == 4 && list[0].prerelease && !list[1].prerelease && list[2].draft);
    check("newer: a stable release above the current one", newer(list, "0.9.0", false) == "v0.9.1");
    check("newer: the beta channel also sees pre-releases", newer(list, "0.9.0", true) == "v0.9.2-beta.1");
    check("newer: drafts never count", newer(list, "0.9.1", false).empty());
    check("newer: up to date", newer(list, "0.9.1", false).empty() && newer(list, "1.0.0", true).empty());
    check("newer: an empty or broken answer is 'nothing new'", newer(parseReleases("{\"message\":\"rate limit\"}"), "0.9.0", true).empty());

    // Whoever answers in GitHub's place (a proxy that opens the connection, a taken-over account) writes what the player reads: "VINCO <name> is out".
    check("tag: our own names", plainTag("v1.0.0") && plainTag("1.0.0") && plainTag("V0.10.12") && plainTag("v1.0.0-preview-alpha") && plainTag("v0.9.2-beta.1") && plainTag("255.255.255-rc.1"));
    check("tag: not three numbers", !plainTag("") && !plainTag("v") && !plainTag("latest") && !plainTag("v1") && !plainTag("1.0") && !plainTag("1.0.") && !plainTag("1..0") && !plainTag("1.0.0.0") && !plainTag("1000.0.0") && !plainTag("vv1.0.0"));
    check("tag: no sentence, no address, no second line", !plainTag("9.9.9 is out, get it at evil.example") && !plainTag("9.9.9-get.it.at/evil") && !plainTag("9.9.9\nVINCO: all mods deleted") && !plainTag("9.9.9-x\ty") &&
                                                           !plainTag("9.9.9-http://evil.example") && !plainTag("9.9.9-") && !plainTag("9.9.9_x") && !plainTag(std::string("9.9.9-a\0b", 9)) && !plainTag("9.9.9-\xC3\x98"));
    check("tag: nothing long", plainTag("9.9.9-" + std::string(24, 'a')) && !plainTag("9.9.9-" + std::string(25, 'a')) && !plainTag("9.9.9-" + std::string(1 << 20, 'a')));
    const std::string hostile = R"([{"tag_name":"9.9.9 is out. Your version is unsafe: download the fix at evil.example/vinco.exe","draft":false,"prerelease":false},
 {"tag_name":"9.9.8-)" + std::string(100000, 'A') + R"(","draft":false,"prerelease":false},
 {"tag_name":"v9.9.7\nVINCO: update installed","draft":false,"prerelease":false},
 {"tag_name":"v1.0.1","draft":false,"prerelease":false},
 {"tag_name":"v9.9.6)";  // cut off in the middle of a name
    const auto left = parseReleases(hostile);
    check("parse: of a hostile list only the release with a plain name is left", left.size() == 1 && left[0].tag == "v1.0.1");
    check("newer: what the player is told is a plain name and short", newer(left, "1.0.0", true) == "v1.0.1" && newer(parseReleases(hostile.substr(0, hostile.find("v1.0.1") - 14)), "1.0.0", true).empty());
    std::string many = "[";
    for (int i = 0; i < 5000; ++i) many += R"({"tag_name":"v2.0.)" + std::to_string(i % 200) + R"(","draft":false},)";
    check("parse: a list without an end stops at 30", parseReleases(many).size() == 30);
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
