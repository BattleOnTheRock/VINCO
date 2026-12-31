// Update check (VINCO 0.9.0, ROADMAP.md P2): the pure part, tested by tests/updatetest.cpp. The menu asks GitHub's
// public release list (api.github.com/repos/BattleOnTheRock/VINCO/releases) only when the player switched the check on
// or asked for it; it reads the version names, says when a newer one is out and opens nothing, downloads nothing and
// installs nothing. No data about the player is sent: a plain GET with a generic user agent.
// What comes back is a stranger's text until it is read: a name that is not written like a version of ours is no release (plainTag), so
// nothing else of an answer ever reaches the screen or the log.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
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

// "v1.0.0", "1.2.3-preview-alpha", "v0.9.2-beta.1": three numbers with dots, then at most 24 letters, digits, dots and hyphens behind a
// hyphen. The name is shown to the player and written into the log as it comes. So nothing else is one: no blank, no sentence, no address,
// no second line, nothing long. (versionNumber alone takes "9.9.9 is out, get it at ..." for 9.9.9.)
inline bool plainTag(std::string_view tag) {
    size_t at = !tag.empty() && (tag[0] == 'v' || tag[0] == 'V') ? 1 : 0;
    for (int part = 0; part < 3; ++part) {
        const size_t from = at;
        while (at < tag.size() && tag[at] >= '0' && tag[at] <= '9') ++at;
        if (at == from || at - from > 3) return false;
        if (part < 2 && (at >= tag.size() || tag[at++] != '.')) return false;
    }
    if (at == tag.size()) return true;
    if (tag[at++] != '-' || at == tag.size() || tag.size() - at > 24) return false;
    return std::all_of(tag.begin() + static_cast<std::ptrdiff_t>(at), tag.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-'; });
}

// One value of the release list: the first "KEY": between AT and END, then the text between the quotes, or the bare word (true, a number)
// up to the next comma or bracket. "" when the key is not there or no quote closes before END. Tag names hold no escapes.
inline std::string field(const std::string& json, size_t at, size_t end, const char* key) {
    const std::string_view part = std::string_view(json).substr((std::min)(at, json.size()), end > at ? end - at : 0);
    const std::string name = "\"" + std::string(key) + "\":";
    size_t from = part.find(name);
    if (from == std::string_view::npos) return {};
    from = part.find_first_not_of(" \t\r\n", from + name.size());
    if (from == std::string_view::npos) return {};
    if (part[from] == '"') {
        const size_t close = part.find('"', from + 1);
        return close == std::string_view::npos ? std::string() : std::string(part.substr(from + 1, close - from - 1));
    }
    std::string_view word = part.substr(from, part.find_first_of(",}", from) - from);
    word = word.substr(0, word.find_last_not_of(" \t\r\n") + 1);
    return std::string(word);
}
// GitHub's release list: each release has "tag_name", then "draft" and "prerelease". Strings in the list are escaped,
// so a quoted key can only be a real key. Releases are taken in order, at most 30; one whose name is no plainTag is left out.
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
        if (plainTag(r.tag)) out.push_back(r);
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
