// A request of the fault reports, held against server/test-reports/FORMAT.md. Written from that page and not from the menu's code, with a small
// JSON reader of its own: so a mistake in menu/fault_report.h does not hide itself. wrongIn() gives the first thing that is wrong, "" for none.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace format {

struct Value {
    enum What { text, number, list, object, broken } what = broken;
    std::string s;
    long long n = 0;
    std::vector<Value> items;
    std::vector<std::pair<std::string, Value>> fields;
    const Value* at(const std::string& name) const {
        for (const auto& f : fields) if (f.first == name) return &f.second;
        return nullptr;
    }
};
class Reader {
public:
    explicit Reader(const std::string& t) : t_(t) {}
    Value whole() {
        Value v = value();
        blank();
        return at_ == t_.size() && good_ ? v : Value{};
    }
private:
    void blank() { while (at_ < t_.size() && (t_[at_] == ' ' || t_[at_] == '\n' || t_[at_] == '\r' || t_[at_] == '\t')) ++at_; }
    bool take(char c) { return blank(), at_ < t_.size() && t_[at_] == c ? ++at_, true : false; }
    std::string text() {
        const size_t end = t_.find('"', at_);
        if (end == std::string::npos) return good_ = false, "";
        const std::string s = t_.substr(at_, end - at_);
        if (s.find('\\') != std::string::npos) good_ = false;  // nothing in the format needs one
        return at_ = end + 1, s;
    }
    Value value() {
        Value v;
        if (take('"')) return v.what = Value::text, v.s = text(), v;
        if (take('[')) {
            v.what = Value::list;
            if (take(']')) return v;
            do v.items.push_back(value()); while (good_ && take(','));
            return good_ = good_ && take(']'), v;
        }
        if (take('{')) {
            v.what = Value::object;
            if (take('}')) return v;
            do {
                if (!take('"')) return good_ = false, v;
                const std::string name = text();
                if (!take(':') || v.at(name)) return good_ = false, v;
                v.fields.emplace_back(name, value());
            } while (good_ && take(','));
            return good_ = good_ && take('}'), v;
        }
        blank();
        const size_t from = at_;
        while (at_ < t_.size() && t_[at_] >= '0' && t_[at_] <= '9') ++at_;
        if (at_ == from || at_ - from > 9) return good_ = false, v;
        return v.what = Value::number, v.n = std::atoll(t_.substr(from, at_ - from).c_str()), v;
    }
    const std::string& t_;
    size_t at_ = 0;
    bool good_ = true;
};

inline bool is(const Value* v, const char* how) { return v && v->what == Value::text && std::regex_match(v->s, std::regex(how)); }
inline std::string names(const Value& v, std::vector<std::string> want, const std::string& where) {
    std::vector<std::string> got;
    for (const auto& f : v.fields) got.push_back(f.first);
    std::sort(got.begin(), got.end()), std::sort(want.begin(), want.end());
    return v.what == Value::object && got == want ? "" : where + ": not exactly these fields";
}

inline std::string wrongIn(const std::string& body, const std::string& version, Value* out = nullptr) {
    static const char* const P = "(menu|hook|studio|game|layer|windows)\\+[0-9a-f]{1,8}|other";
    static const char* const W = "[a-z][a-z0-9-]{0,39}";
    if (body.size() > 32 * 1024) return "longer than 32 KB";
    for (const char c : body) if ((c < 0x20 && c != '\n' && c != '\r' && c != '\t') || c > 0x7e) return "a letter that is not ASCII";
    const Value r = Reader(body).whole();
    if (r.what != Value::object) return "no JSON";
    if (out) *out = r;
    if (const std::string e = names(r, {"format", "once", "menu", "game", "layer", "faults"}, "request"); !e.empty()) return e;
    if (r.at("format")->what != Value::number || r.at("format")->n != 1) return "format";
    if (!is(r.at("once"), "[0-9a-f]{16}")) return "once";
    if (r.at("menu")->what != Value::text || r.at("menu")->s != version) return "menu";
    if (!is(r.at("game"), "[0-9.]{1,20}|unknown")) return "game";
    if (!is(r.at("layer"), "vodka|cnf|other")) return "layer";
    const Value& faults = *r.at("faults");
    if (faults.what != Value::list || faults.items.empty() || faults.items.size() > 5) return "faults: 1 to 5";
    std::set<std::string> seen;
    for (const Value& f : faults.items) {
        if (const std::string e = names(f, {"kind", "code", "at", "native", "thread", "stack", "count", "played", "state", "mods", "foreign", "trail"}, "fault"); !e.empty()) return e;
        const Value *kind = f.at("kind"), *code = f.at("code"), *at = f.at("at");
        if (!is(kind, "crash|script|guard|stall")) return "kind";
        const std::string k = kind->s;
        if (!is(code, k == "crash" ? "[0-9a-f]{8}" : k == "script" ? "nil|call|type|args|memory|time|other" : k == "guard" ? W : "250|500|1000|3000")) return "code";
        if (!is(at, k == "crash" || k == "stall" ? P : k == "guard" ? W : "[a-z][a-z0-9-]{0,39}/[a-z][a-z0-9-]{0,39}:[1-9][0-9]{0,4}")) return "at";
        if (!seen.insert(k + " " + code->s + " " + at->s).second) return "the same fault twice";
        if (!is(f.at("native"), "[0-9a-f]{16}|none")) return "native";
        if (!is(f.at("thread"), "menu|other")) return "thread";
        const Value &stack = *f.at("stack"), &count = *f.at("count"), &state = *f.at("state"), &mods = *f.at("mods"), &trail = *f.at("trail");
        if (stack.what != Value::list || stack.items.size() > 12) return "stack";
        for (const Value& s : stack.items) if (!is(&s, P)) return "stack: a place";
        if (count.what != Value::number || count.n < 1 || count.n > 999) return "count";
        if (!is(f.at("played"), "0-5|5-30|30-120|120\\+")) return "played";
        static const std::vector<std::pair<const char*, const char*>> kState = {
            {"on", "foot|car|bike|boat|plane|heli|other|unknown"}, {"mission", "yes|no|unknown"}, {"screen", "play|load|film|pause|unknown"}, {"day", "day|night|unknown"},
            {"weather", "clear|clouds|rain|storm|fog|other|unknown"}, {"stars", "0|1-2|3\\+|unknown"}, {"fps", "0-30|30-60|60\\+|unknown"}, {"memory", "ok|low|unknown"}, {"menu", "open|closed|unknown"}};
        std::vector<std::string> want;
        for (const auto& s : kState) want.push_back(s.first);
        if (const std::string e = names(state, want, "state"); !e.empty()) return e;
        for (const auto& s : kState) if (!is(state.at(s.first), s.second)) return std::string("state: ") + s.first;
        if (mods.what != Value::list || mods.items.size() > 64) return "mods";
        for (size_t i = 0; i < mods.items.size(); ++i) if (!is(&mods.items[i], W) || (i && !(mods.items[i - 1].s < mods.items[i].s))) return "mods: a word, sorted, each once";
        if (!is(f.at("foreign"), "0|1-3|4\\+")) return "foreign";
        if (trail.what != Value::list || trail.items.size() > 30) return "trail";
        size_t before = 0;
        for (const Value& s : trail.items) {
            if (s.what != Value::list || s.items.size() != 2) return "trail: a pair";
            if (!is(&s.items[0], "row:[0-9a-f]{8}|[a-z][a-z0-9-]{0,39}(:[a-z][a-z0-9-]{0,39})?") || s.items[0].s == "row") return "trail: a step";
            static const std::vector<std::string> kAgo{"long", "5m", "30s", "5s"};
            const size_t ago = static_cast<size_t>(std::find(kAgo.begin(), kAgo.end(), s.items[1].s) - kAgo.begin());
            if (ago == kAgo.size() || ago < before) return "trail: oldest first";
            before = ago;
        }
    }
    return "";
}

}  // namespace format
