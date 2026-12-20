// Update check (VINCO 0.9.0, ROADMAP.md P2): the pure part, tested by tests/updatetest.cpp. The menu asks GitHub's
// public release list (api.github.com/repos/BattleOnTheRock/VINCO/releases) only when the player switched the check on
// or asked for it; it reads the version names, says when a newer one is out and opens nothing, downloads nothing and
// installs nothing. No data about the player is sent: a plain GET with a generic user agent.
#pragma once
#include <cstdlib>
#include <string>
#include <vector>

namespace vhupdate {

struct Release { std::string tag; bool prerelease = false, draft = false; };

// "v0.9.0" / "0.9.0-beta.1" -> 0x000900 major/minor/patch; -1 when it is not a version.
inline long versionNumber(const std::string& tag) {
    size_t at = (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) ? 1 : 0;
    long parts[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        if (at >= tag.size() || tag[at] < '0' || tag[at] > '9') return i == 0 ? -1 : (parts[0] << 16 | parts[1] << 8 | parts[2]);
        char* end = nullptr;
        const long v = std::strtol(tag.c_str() + at, &end, 10);
        if (v < 0 || v > 255) return -1;
        parts[i] = v;
        at = static_cast<size_t>(end - tag.c_str());
        if (at < tag.size() && tag[at] == '.') ++at;
        else break;
    }
    return parts[0] << 16 | parts[1] << 8 | parts[2];
}

// The value of "KEY": in one release object, from AT up to the object's end (string or true/false).
inline std::string field(const std::string& json, size_t at, size_t end, const char* key) {
    const std::string k = std::string("\"") + key + "\":";
    size_t p = json.find(k, at);
    if (p == std::string::npos || p >= end) return {};
    p += k.size();
    while (p < end && json[p] == ' ') ++p;
    if (p < end && json[p] == '"') {
        const size_t q = json.find('"', p + 1);
        return q == std::string::npos || q > end ? std::string() : json.substr(p + 1, q - p - 1);
    }
    size_t q = p;
    while (q < end && json[q] != ',' && json[q] != '}') ++q;
    return json.substr(p, q - p);
}

// GitHub's release list: each release has "tag_name", then "draft" and "prerelease". Strings in the list are escaped,
// so a quoted key can only be a real key. Releases are taken in order, at most 30.
inline std::vector<Release> parseReleases(const std::string& json) {
    std::vector<Release> out;
    size_t at = 0;
    while (out.size() < 30) {
        const size_t tag = json.find("\"tag_name\":", at);
        if (tag == std::string::npos) break;
        size_t next = json.find("\"tag_name\":", tag + 11);
        if (next == std::string::npos) next = json.size();
        Release r;
        r.tag = field(json, tag, next, "tag_name");
        r.draft = field(json, tag, next, "draft") == "true";
        r.prerelease = field(json, tag, next, "prerelease") == "true";
        if (!r.tag.empty()) out.push_back(r);
        at = next;
    }
    return out;
}

// The newest release above CURRENT ("0.9.0"); pre-releases only with BETA. Empty: up to date (or nothing readable).
inline std::string newer(const std::vector<Release>& list, const std::string& current, bool beta) {
    const long have = versionNumber(current);
    long best = have;
    std::string tag;
    for (const Release& r : list) {
        if (r.draft || (r.prerelease && !beta)) continue;
        const long v = versionNumber(r.tag);
        if (v > best) best = v, tag = r.tag;
    }
    return tag;
}

}  // namespace vhupdate
