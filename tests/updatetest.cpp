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
    printf("%s: %d passed, %d failed\n", g_fail ? "FAIL" : "PASS", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
