// Looks at a page of an app on the phone (phone_core.h) as a reader would, without the game: is every text there, is one cut off,
// does something that costs money ask first? The release test uses it in the game on the pages as they are, and
// tests/phonepagestest.cpp on every page of the built-in mods, in all three languages.
#pragma once
#include "phone_core.h"

#include <set>

namespace vhphone {
// The whole page at once, on a glass that is as wide as the real one and as high as the page needs.
inline std::set<std::string>& cutSeen() { static std::set<std::string> s; return s; }
inline std::vector<std::string> cutTexts(const Page& page, const Style& style = {}) {  // the texts that do not fit, as they are shown now
    int cuts = 0;
    cutSeen().clear();
    const Canvas c{[](float, float, float, float, uint32_t) {}, [](const float*, int, uint32_t) {},
                   [](const char* s, float, float, float, uint32_t, int) {
                       const std::string t = s;
                       if (t.size() > 3 && t.compare(t.size() - 3, 3, "\xE2\x80\xA6") == 0) cutSeen().insert(t);
                   },
                   nullptr, false, &cuts};
    const auto look = [&c, &style](const Page& p, bool ask) {
        Phone one;
        App a;
        a.key = "a", a.name = "-", a.fill = [&p](const std::string&, Page& out) { return out = p, true; };
        const Box glass{0.f, 0.f, kUnits, 40000.f};
        one.style(style), one.add(a), one.open(), one.openApp("a");
        for (int i = 0; i < 10; ++i) one.tick(0.05f, {}, glass);
        one.draw(c, glass, "12:00", "-");
        if (!ask) return;
        Input in;
        in.keys = {K_ENTER}, one.tick(0.01f, in, glass);
        one.draw(c, glass, "12:00", "-");
    };
    look(page, false);
    for (const Item& i : page.items) {  // its question and its reason stand somewhere else than the page
        if (i.confirm.empty() && i.why.empty()) continue;
        Page p;
        p.title = "-", p.items = {i};
        if (p.items[0].act < 0 && p.items[0].open.empty()) p.items[0].act = 1;
        look(p, true);
        if (!i.confirm.empty() && !i.why.empty()) p.items[0].why.clear(), look(p, true);
    }
    return {cutSeen().begin(), cutSeen().end()};
}
inline bool costs(const std::string& s) {  // "$5"
    for (size_t i = s.find('$'); i != std::string::npos; i = s.find('$', i + 1)) if (i + 1 < s.size() && s[i + 1] >= '1' && s[i + 1] <= '9') return true;
    return false;
}
inline std::vector<std::string> pageFaults(const Page& p) {
    std::vector<std::string> out;
    const auto text = [&out](const char* where, const std::string& s) {
        for (const char* bad : {"nil", "nan", "inf", "-nan(ind)", "true", "false"}) {
            const size_t n = strlen(bad), at = s.find(bad);
            const auto letter = [&s](size_t i) { return i < s.size() && (isalpha(static_cast<unsigned char>(s[i])) || static_cast<unsigned char>(s[i]) >= 0x80); };
            if (at != std::string::npos && !letter(at + n) && !(at && letter(at - 1))) { out.push_back(std::string(where) + " \"" + s + "\""); return; }
        }
        for (const char* bad : {"table: 0", "function: 0", "userdata: ", "%d", "%s", "$-"}) if (s.find(bad) != std::string::npos) { out.push_back(std::string(where) + " \"" + s + "\""); return; }
    };
    if (p.title.empty()) out.push_back("no title");
    if (p.items.empty()) out.push_back("nothing on it");
    text("title", p.title);
    for (const Item& i : p.items) {
        if (i.text.empty() && i.kind != Item::CHART) out.push_back("an item without a text");
        text("text", i.text), text("sub", i.sub), text("right", i.right), text("why", i.why), text("question", i.confirm);
        for (const auto& f : i.fields) text("field", f.first), text("field", f.second);
        if (i.act >= 0 && i.open.empty() && i.confirm.empty() && i.why.empty() && (i.kind == Item::ROW || i.kind == Item::BUTTON)) {
            if (costs(i.text) || costs(i.right)) out.push_back("costs money and does not ask: \"" + i.text + "\" " + i.right);
            if (i.danger) out.push_back("is dangerous and does not ask: \"" + i.text + "\"");
        }
        if (!std::isfinite(i.value)) out.push_back("a bar without a value: \"" + i.text + "\"");
    }
    return out;
}
}  // namespace vhphone
