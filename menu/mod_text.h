// Small text work that the Lua host and the mod library both need: lines, manifest.ini, versions, one JSON text (SPEC 5.13).
// No Windows, no Lua, no globals. Tested by tests/modindextest.cpp.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "text_core.h"

namespace vhmods {

using textcore::lower;
using textcore::splitList;
// Blanks, tabs and line ends off both ends: these texts are written by hand.
inline std::string trim(std::string_view text) { return textcore::trim(text, textcore::kBlanksAndTabs); }

// The lines of a text without their line ends, the empty ones too; a mark for UTF-8 (EF BB BF) at the start goes.
inline std::vector<std::string> lines(std::string text) {
    std::vector<std::string> out;
    textcore::Lines reader = textcore::Lines::of(std::move(text));
    for (std::string_view line; reader.raw(line);) out.emplace_back(line);
    return out;
}

// The lines "key = value" of a manifest.ini. A line that starts with # or ; is a note, and so is what follows a blank and a # or ;
// behind a value. Later lines win. Keys come in small letters, whatever the file has.
inline std::map<std::string, std::string> parseManifest(const std::string& text) {
    std::map<std::string, std::string> out;
    for (const std::string& line : lines(text)) {
        const std::string whole = trim(line);
        const size_t equals = whole.find('=');
        if (whole.empty() || whole[0] == '#' || whole[0] == ';' || equals == std::string::npos) continue;
        const std::string key = lower(trim(whole.substr(0, equals)));
        if (key.empty()) continue;
        size_t end = equals + 1;
        for (; end < whole.size(); ++end)
            if ((whole[end] == '#' || whole[end] == ';') && (whole[end - 1] == ' ' || whole[end - 1] == '\t')) break;
        out[key] = trim(whole.substr(equals + 1, end - equals - 1));
    }
    return out;
}

// The steps of a guide.txt, one a line and 40 at most. A line "title: ..." sets the title, else it stays as it was given; empty lines
// and those that start with # are left out. False: no step.
constexpr size_t kGuideStepsMost = 40;
inline bool guideSteps(const std::string& text, std::string* title, std::vector<std::string>* steps) {
    steps->clear();
    for (const std::string& raw : lines(text)) {
        std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        if (lower(line.substr(0, 6)) == "title:") {
            const std::string words = trim(line.substr(6));
            if (title && !words.empty()) *title = words;
        } else if (steps->size() < kGuideStepsMost) {
            steps->push_back(std::move(line));
        }
    }
    return !steps->empty();
}

// "1.2.3" -> 0x010203, each number 0 to 255; false for anything else, and *out stays as it was.
inline bool parseVersion(const std::string& text, uint32_t* out) {
    uint32_t version = 0;
    size_t at = 0;
    for (int part = 0; part < 3; ++part) {
        if (part && (at >= text.size() || text[at++] != '.')) return false;
        uint32_t number = 0;
        const size_t from = at;
        for (; at < text.size() && text[at] >= '0' && text[at] <= '9' && at - from < 3; ++at) number = number * 10 + (text[at] - '0');
        if (at == from || number > 255) return false;
        version = version << 8 | number;
    }
    if (at != text.size()) return false;
    *out = version;
    return true;
}
inline std::string versionText(uint32_t version) {  // 0x010203 -> "1.2.3"
    return std::to_string(version >> 16 & 255) + "." + std::to_string(version >> 8 & 255) + "." + std::to_string(version & 255);
}

// A text as JSON writes it, with its quotation marks. Only what JSON does not allow bare is changed: other languages stay readable.
inline std::string jsonString(std::string_view text) { return '"' + textcore::escapeJson(text) + '"'; }

}  // namespace vhmods
