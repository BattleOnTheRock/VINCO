// See foreign_luau.h. The text is cut into pieces; the reader walks over them by the grammar of Luau and changes single pieces where they stand.
#include "foreign_luau.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

namespace lh::foreign {
namespace {

struct Piece {
    enum Kind { name, number, text, mark, broken, end } kind = end;
    std::string before;  // blanks and comments in front of it
    std::string raw;     // as it stands in the script
    std::string out;     // what comes in its place
    int line = 0;
};

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }

// [[ or [==[ at `at`: how many signs of equality, else -1.
int longOpening(const std::string& s, size_t at) {
    if (at >= s.size() || s[at] != '[') return -1;
    size_t i = at + 1;
    while (i < s.size() && s[i] == '=') ++i;
    return i < s.size() && s[i] == '[' ? static_cast<int>(i - at - 1) : -1;
}
size_t longEnd(const std::string& s, size_t from, int signs) {  // behind the closing bracket, npos: it is never closed
    const std::string close = "]" + std::string(static_cast<size_t>(signs), '=') + "]";
    const size_t at = s.find(close, from);
    return at == std::string::npos ? at : at + close.size();
}

// `text {value} text`: a value may hold a text of its own, and that one values again. Where the ` or the } that closes stands; npos: nowhere.
constexpr int kTextsMost = 40;  // inside each other
size_t closing(const std::string& s, size_t at, char end, int deep = 0) {
    if (deep > kTextsMost) return std::string::npos;
    while (at < s.size() && s[at] != end) {
        const char c = s[at];
        size_t to = at;
        if (c == '\\') {
            to = at + 1;
        } else if (c == '{') {
            to = closing(s, at + 1, '}', deep + 1);
        } else if (end == '}' && c == '`') {
            to = closing(s, at + 1, '`', deep + 1);
        } else if (end == '}' && (c == '"' || c == '\'')) {
            for (to = at + 1; to < s.size() && s[to] != c; ++to) to += s[to] == '\\';
        }
        if (to == std::string::npos) return to;
        at = to + 1;
    }
    return at < s.size() ? at : std::string::npos;
}

std::vector<Piece> cut(const std::string& s) {
    std::vector<Piece> all;
    int line = 1;
    size_t at = 0;
    const auto lines = [&](size_t from, size_t to) { line += static_cast<int>(std::count(s.begin() + static_cast<std::ptrdiff_t>(from), s.begin() + static_cast<std::ptrdiff_t>(to), '\n')); };
    if (!s.compare(0, 1, "#")) at = std::min(s.find('\n'), s.size());
    for (;;) {
        Piece p;
        const size_t blank = at;
        for (bool more = true; more;) {
            more = false;
            while (at < s.size() && std::strchr(" \t\r\n\f\v", s[at]) && s[at]) ++at, more = true;
            if (at + 1 < s.size() && s[at] == '-' && s[at + 1] == '-') {
                const int signs = longOpening(s, at + 2);
                at = signs >= 0 ? longEnd(s, at + 2, signs) : s.find('\n', at);
                at = std::min(at, s.size()), more = at < s.size();
            }
        }
        p.before = s.substr(blank, at - blank);
        lines(blank, at);
        p.line = line;
        const size_t from = at;
        if (at >= s.size()) return p.raw.clear(), all.push_back(p), all;
        const char c = s[at];
        if (letter(c)) {
            while (at < s.size() && (letter(s[at]) || digit(s[at]))) ++at;
            p.kind = Piece::name;
        } else if (digit(c) || (c == '.' && at + 1 < s.size() && digit(s[at + 1]))) {
            const bool hex = c == '0' && at + 1 < s.size() && (s[at + 1] | 32) == 'x';
            while (at < s.size() && (letter(s[at]) || digit(s[at]) || (s[at] == '.' && !(at + 1 < s.size() && s[at + 1] == '.')) ||
                                     ((s[at] == '+' || s[at] == '-') && (hex ? (s[at - 1] | 32) == 'p' : (s[at - 1] | 32) == 'e'))))
                ++at;
            p.kind = Piece::number;
        } else if (c == '`') {
            at = closing(s, at + 1, '`');
            p.kind = at == std::string::npos ? Piece::broken : Piece::text;
            at = std::min(at, s.size() - 1) + 1;
        } else if (c == '"' || c == '\'') {
            ++at;
            while (at < s.size() && s[at] != c && s[at] != '\n') at += s[at] == '\\' ? 2 : 1;
            p.kind = at < s.size() && s[at] == c ? Piece::text : Piece::broken;
            at = std::min(at + 1, s.size());
        } else if (const int signs = longOpening(s, at); signs >= 0) {
            at = longEnd(s, at, signs);
            p.kind = at == std::string::npos ? Piece::broken : Piece::text;
            at = std::min(at, s.size());
        } else {
            static const char* const marks[] = {"...", "..=", "//=", "..", "==", "~=", "<=", ">=", "->", "::", "//", "+=", "-=", "*=", "/=", "%=", "^="};
            size_t n = 1;
            for (const char* m : marks)
                if (!s.compare(at, std::strlen(m), m)) { n = std::strlen(m); break; }
            at += n, p.kind = Piece::mark;
        }
        p.raw = p.out = s.substr(from, at - from);
        lines(from, at);
        all.push_back(std::move(p));
    }
}

struct Fault { int line; std::string what; };
constexpr size_t kTargetMost = 64u << 10;  // bytes of what stands in front of += in our words; a real one has some dozens

class Script {
public:
    explicit Script(std::vector<Piece> pieces) : p_(std::move(pieces)) {}
    std::string run() {
        block();
        if (now().kind != Piece::end) unexpected();
        std::string out;
        for (const Piece& p : p_) (out += p.before) += p.out;
        return out;
    }

private:
    std::vector<Piece> p_;
    size_t at_ = 0;
    int depth_ = 0, loops_ = 0;
    struct Loop {
        int number = 0;
        bool goesOn = false;             // a continue stands in it
        size_t from = 0;                 // where the statement of its body begins that holds the first one
        std::vector<std::string> after;  // the locals its body makes behind that
    };
    std::vector<Loop> loop_;
    size_t madeAt_ = 0;                  // where the last "local" began, and what it made
    std::vector<std::string> made_;

    struct Deeper {
        Script& s;
        explicit Deeper(Script& script) : s(script) { if (++s.depth_ > 180) s.fail("it goes too deep"); }
        ~Deeper() { --s.depth_; }
    };

    [[noreturn]] void fail(const std::string& what) { throw Fault{now().line, what}; }
    [[noreturn]] void unexpected() { fail(now().kind == Piece::end ? "it ends too early" : "\"" + now().raw.substr(0, 24) + "\" is not expected here"); }
    const Piece& now() const { return p_[at_]; }
    const Piece& next(size_t n = 1) const { return p_[std::min(at_ + n, p_.size() - 1)]; }
    bool is(const char* raw) const { return now().raw == raw && now().kind != Piece::text; }
    bool isNext(const char* raw, size_t n = 1) const { return next(n).raw == raw && next(n).kind != Piece::text; }
    void go() { if (now().kind == Piece::end) unexpected(); ++at_; }
    bool take(const char* raw) { return is(raw) && (go(), true); }
    void want(const char* raw) { if (!take(raw)) fail("\"" + std::string(raw) + "\" is missing before \"" + now().raw.substr(0, 24) + "\""); }
    static bool reserved(const std::string& w) {
        static const char* const words[] = {"and", "break", "do", "else", "elseif", "end", "false", "for", "function", "if", "in", "local", "nil", "not", "or", "repeat", "return", "then", "true", "until", "while"};
        return std::any_of(std::begin(words), std::end(words), [&](const char* one) { return w == one; });
    }
    void nameHere() {
        if (now().kind != Piece::name || reserved(now().raw)) unexpected();
        if (now().raw == "goto") p_[at_].out = "goto_";  // a word of its own in Lua, a name like any other here
        go();
    }
    void drop(size_t from, size_t to) {  // the comments go too: one could stand open at the end of a line that others follow
        for (size_t i = from; i < to; ++i) p_[i].out.clear();
    }

    // ---- types: read and dropped ----
    void typeList(const char* close) {
        while (!is(close)) {
            if (now().kind == Piece::name && isNext(":")) go(), go();
            take("...");
            if (is(close)) break;
            type();
            if (!take(",")) break;
        }
        want(close);
    }
    void typeArguments() {  // <A, B...>
        want("<");
        while (!is(">")) {
            if (now().kind == Piece::end) unexpected();
            take("...");
            if (is("=")) go();
            type();
            take("...");
            if (take("=")) type();
            if (!take(",")) break;
        }
        want(">");
    }
    void oneType() {
        const Deeper deeper(*this);
        if (is("<")) typeArguments();  // of a function
        if (take("(")) {
            typeList(")");
            if (take("->")) result();
        } else if (take("{")) {
            while (!is("}")) {
                if ((is("read") || is("write")) && next().kind == Piece::name) go();
                if (take("[")) type(), want("]"), want(":"), type();
                else if (now().kind == Piece::name && isNext(":")) go(), go(), type();
                else type();
                if (!take(",") && !take(";")) break;
            }
            want("}");
        } else if (now().kind == Piece::text) {
            go();
        } else if (is("typeof") && isNext("(")) {
            go(), go(), expression(), want(")");
        } else if (now().kind == Piece::name && (!reserved(now().raw) || is("nil") || is("true") || is("false"))) {
            go();
            while (is(".") && next().kind == Piece::name) go(), go();
            if (is("<")) typeArguments();
        } else {
            unexpected();
        }
        while (take("?")) {}
    }
    void type() {
        if (is("|") || is("&")) go();
        for (oneType(); is("|") || is("&");) go(), oneType();
    }
    void result() {  // of a function: a type, several in brackets, or a list of any length
        if (take("...")) return type();
        type();
        if (take("...")) return;
    }
    void typeBehind(const char* sign) {  // ": T" or ":: T"
        if (!is(sign)) return;
        const size_t from = at_;
        go();
        const bool of = take("...");
        static_cast<void>(of);
        type();
        take("...");
        drop(from, at_);
    }

    // ---- expressions ----
    void arguments() {
        if (take("(")) {
            if (!is(")")) list();
            want(")");
        } else if (is("{")) {
            table();
        } else if (now().kind == Piece::text) {
            textHere();
        } else {
            unexpected();
        }
    }
    void table() {
        const Deeper deeper(*this);
        want("{");
        while (!is("}")) {
            if (take("[")) expression(), want("]"), want("="), expression();
            else if (now().kind == Piece::name && isNext("=")) go(), go(), expression();
            else expression();
            if (!take(",") && !take(";")) break;
        }
        want("}");
    }
    void body() {  // of a function, from its brackets on
        const Deeper deeper(*this);
        if (is("<")) { const size_t from = at_; typeArguments(); drop(from, at_); }
        want("(");
        while (!is(")")) {
            if (take("...")) { typeBehind(":"); break; }
            nameHere(), typeBehind(":");
            if (!take(",")) break;
        }
        want(")");
        if (is(":")) {
            const size_t from = at_;
            go(), result();
            drop(from, at_);
        }
        std::vector<Loop> outer;
        outer.swap(loop_);  // a continue in here has nothing to do with a loop out there
        block();
        want("end");
        outer.swap(loop_);
    }
    // `text {expression} text` becomes ("text " .. tostring(__s(expression)) .. " text").
    void textHere() {
        Piece& piece = p_[at_];
        const std::string raw = piece.raw;
        if (raw.empty() || raw[0] != '`') return go();
        std::string out = "(", part;
        bool any = false;
        const auto add = [&](const std::string& one) { out += (any ? " .. " : "") + one, any = true; };
        for (size_t i = 1; i + 1 < raw.size();) {
            if (!raw.compare(i, 3, "\\u{")) {  // a letter by its number, not a value
                const size_t close = raw.find('}', i);
                if (close == std::string::npos) fail("a { in a text is never closed");
                part += raw.substr(i, close + 1 - i), i = close + 1;
                continue;
            }
            if (raw[i] == '\\' && i + 2 < raw.size()) {
                if (raw[i + 1] == '{' || raw[i + 1] == '`' || raw[i + 1] == '}') part += raw[i + 1];
                else part += raw.substr(i, 2);
                i += 2;
                continue;
            }
            if (raw[i] == '{') {
                const size_t close = closing(raw, i + 1, '}');
                if (close == std::string::npos) fail("a { in a text is never closed");
                add('"' + part + '"'), part.clear();
                Script inner(cut("return " + raw.substr(i + 1, close - i - 1)));
                inner.depth_ = depth_ + 1;
                if (inner.depth_ > 180) fail("it goes too deep");
                std::string value;
                try {
                    value = inner.run().substr(7);
                } catch (Fault& f) {
                    throw Fault{piece.line + f.line - 1, f.what};
                }
                add("tostring(__s(" + value + "))");
                i = close + 1;
                continue;
            }
            if (raw[i] == '"') part += "\\\"";
            else if (raw[i] == '\n') part += "\\\n";
            else if (raw[i] != '\r') part += raw[i];
            ++i;
        }
        if (!part.empty() || !any) add('"' + part + '"');
        piece.out = out + ")";
        go();
    }
    // What can be called or indexed. last: where its last index begins, 0 when it is a plain name or a call.
    bool suffixed(size_t* last = nullptr) {
        size_t index = 0;
        bool call = false;
        if (take("(")) expression(), want(")");
        else nameHere();
        for (;;) {
            if (is(".")) {
                index = at_, call = false;
                go();
                if (now().kind != Piece::name) unexpected();
                go();
            } else if (is("[")) {
                index = at_, call = false;
                go(), expression(), want("]");
            } else if (is(":") && next().kind == Piece::name && (isNext("(", 2) || isNext("{", 2) || next(2).kind == Piece::text)) {
                go(), go(), arguments(), index = 0, call = true;
            } else if (is("(") || is("{") || now().kind == Piece::text) {
                arguments(), index = 0, call = true;
            } else {
                break;
            }
        }
        if (last) *last = index;
        return call;
    }
    void simple() {
        if (now().kind == Piece::number) {
            std::string& n = p_[at_].out;
            n.erase(std::remove(n.begin(), n.end(), '_'), n.end());
            if (n.size() > 2 && n[0] == '0' && (n[1] | 32) == 'b') {
                unsigned long long value = 0;
                for (size_t i = 2; i < n.size(); ++i) {
                    if (n[i] != '0' && n[i] != '1') unexpected();
                    value = value * 2 + static_cast<unsigned long long>(n[i] - '0');
                }
                n = std::to_string(value);
            }
            go();
        } else if (now().kind == Piece::text) {
            textHere();
        } else if (is("nil") || is("true") || is("false") || is("...")) {
            go();
        } else if (is("{")) {
            table();
        } else if (is("function")) {
            go(), body();
        } else if (is("if")) {
            choice();
        } else {
            suffixed();
        }
    }
    void choice() {  // if a then b elseif c then d else e, as a value
        const size_t first = at_;
        go(), expression();
        p_[first].out = "(function() if";
        for (;;) {
            if (!is("then")) unexpected();
            p_[at_].out = "then return (";  // in brackets: one value, also of a call that gives several or none
            go(), expression();
            p_[at_ - 1].out += ")";
            if (!is("elseif")) break;
            go(), expression();
        }
        if (!is("else")) fail("a choice as a value needs an else");
        p_[at_].out = "else return (";
        go(), expression();
        p_[at_ - 1].out += ") end end)()";
    }
    // Luau has one kind of number and writes 10 / 2 as "5", Lua as "5.0". What .. joins goes through __s (foreign_scripts.cpp), a text need not.
    void joined(size_t from) {
        if (at_ == from + 1 && p_[from].kind == Piece::text) return;
        p_[from].out = "__s(" + p_[from].out, p_[at_ - 1].out += ")";
    }
    void expression() {
        const Deeper deeper(*this);
        size_t from = at_;   // where the part begins that a .. in front of it or behind it joins
        bool joins = false;  // there is one in front of it
        for (;;) {
            while (is("not") || is("-") || is("#") || is("~")) go();
            simple();
            while (is("::")) typeBehind("::");
            static const char* const between[] = {"+", "-", "*", "/", "%", "^", "..", "<", "<=", ">", ">=", "==", "~=", "//", "and", "or", "&", "|", "~"};
            if (now().kind == Piece::text || std::none_of(std::begin(between), std::end(between), [&](const char* m) { return now().raw == m; })) return joins ? joined(from) : void();
            static const char* const closer[] = {"+", "-", "*", "/", "%", "^", "//"};  // these bind more than .. does and stay inside its part
            if (std::any_of(std::begin(closer), std::end(closer), [&](const char* m) { return now().raw == m; })) { go(); continue; }
            const bool dots = now().raw == "..";
            if (joins || dots) joined(from);
            go();
            joins = dots, from = at_;
        }
    }
    void list() {
        do expression();
        while (take(","));
    }

    // ---- statements ----
    void loopBody(const char* close, std::vector<std::string>* jumpedOver = nullptr) {
        loop_.emplace_back().number = ++loops_;
        block(true);
        if (!is(close)) want(close);
        const Loop mine = std::move(loop_.back());
        loop_.pop_back();
        // A block of its own: a return may only stand at the end of one, and no label may follow it. It begins with the first continue and
        // not before: the condition of a repeat sees the locals of the body.
        if (mine.goesOn) {
            p_[mine.from].out = " do " + p_[mine.from].out;
            p_[at_].out = " end ::__on" + std::to_string(mine.number) + ":: " + p_[at_].out;
        }
        if (jumpedOver) *jumpedOver = mine.after;
        go();
    }
    void untilCondition(const std::vector<std::string>& jumpedOver) {  // Luau refuses such a script as well; for us the name would be another one
        const size_t from = at_;
        expression();
        for (size_t i = from; i < at_; ++i)
            for (const std::string& name : jumpedOver) {
                const Piece& p = p_[i];
                const bool field = p_[i - 1].raw == "." || p_[i - 1].raw == ":" || (i + 1 < p_.size() && p_[i + 1].raw == "=");
                if (p.kind == Piece::name ? p.raw == name && !field && !p.out.empty() : p.kind == Piece::text && p.raw[0] == '`' && p.raw.find(name) != std::string::npos)
                    throw Fault{p.line, "the condition reads \"" + name + "\", and a continue jumps over the line that makes it"};
            }
    }
    void compound(size_t from, size_t last) {  // a.b += c
        const std::string sign = now().raw.substr(0, now().raw.size() - 1);
        const size_t here = at_;
        const auto pieces = [&](size_t a, size_t b) {
            std::string all;
            for (size_t i = a; i < b; ++i) {
                (all += p_[i].out) += ' ';
                // A target in brackets is written twice, and one inside of another doubles each time: 44 of them were 2^44 copies.
                if (all.size() > kTargetMost) fail("the left side of this assignment is too long");
            }
            return all;
        };
        // Written twice as it stands: a name, a.b and a[b]. Anything longer may call something, also without brackets (f{}.x, or a table that
        // makes its fields when they are asked for), and that happens once.
        const bool twice = !last || (p_[last].raw == "." ? here - from == 3 : here - from == 4 && p_[last + 1].raw[0] != '`');
        const auto change = [&sign](const std::string& old) { return sign == ".." ? "__s(" + old + ") .. __s(" : old + " " + sign + " ("; };
        std::string end = ")";
        if (!twice) {
            const std::string owner = pieces(from, last), key = p_[last].raw == "." ? "\"" + p_[last + 1].out + "\"" : pieces(last + 1, here - 1);
            drop(from, here);
            p_[here].out = "do local __o, __k = " + owner + ", " + key + " __o[__k] = " + change("__o[__k]");
            end = ") end";
        } else {
            p_[here].out = "= " + change(pieces(from, here));
        }
        go(), expression();
        p_[at_ - 1].out += end;
    }
    void statement() {
        const Deeper deeper(*this);
        if (take(";")) return;
        if (is("@")) {  // @native in front of a function
            const size_t from = at_;
            go(), nameHere();
            return drop(from, at_);
        }
        if (is("if")) {
            go(), expression(), want("then"), block();
            while (take("elseif")) expression(), want("then"), block();
            if (take("else")) block();
            return want("end");
        }
        if (take("while")) return expression(), want("do"), loopBody("end");
        if (take("do")) return block(), want("end");
        if (take("for")) {
            do nameHere(), typeBehind(":");
            while (take(","));
            if (take("=")) {
                list();
            } else {
                want("in");
                const size_t from = at_;
                list();
                p_[from].out = "__each(" + p_[from].out, p_[at_ - 1].out += ")";
            }
            return want("do"), loopBody("end");
        }
        if (take("repeat")) {
            std::vector<std::string> jumpedOver;
            loopBody("until", &jumpedOver);
            return untilCondition(jumpedOver);
        }
        if (take("function")) {
            nameHere();
            while (take(".") || take(":")) nameHere();
            return body();
        }
        if (is("local") || (is("const") && next().kind == Piece::name)) {
            const size_t from = at_;
            std::vector<std::string> names;
            p_[at_].out = "local";
            go();
            if (take("function")) {
                names.push_back(now().raw), nameHere(), body();
            } else {
                do names.push_back(now().raw), nameHere(), typeBehind(":");
                while (take(","));
                if (take("=")) list();
            }
            madeAt_ = from, made_ = std::move(names);
            return;
        }
        if (is("break")) return go();
        const bool ofTypes = (is("type") && next().kind == Piece::name && (isNext("=", 2) || isNext("<", 2))) || (is("export") && isNext("type"));
        if (ofTypes) {
            const size_t from = at_;
            if (is("export")) go();
            go(), nameHere();
            if (is("<")) typeArguments();
            want("="), type();
            return drop(from, at_);
        }
        if (is("continue") && !isNext("=") && !isNext("(") && !isNext(".") && !isNext("[") && !isNext(",") && !isNext(":") && next().kind != Piece::text) {
            if (loop_.empty()) fail("continue outside of a loop");
            loop_.back().goesOn = true;
            p_[at_].out = "goto __on" + std::to_string(loop_.back().number);
            return go();
        }
        const size_t from = at_;
        size_t last = 0;
        const bool call = suffixed(&last);
        static const char* const changes[] = {"+=", "-=", "*=", "/=", "//=", "%=", "^=", "..="};
        if (!call && std::any_of(std::begin(changes), std::end(changes), [&](const char* m) { return is(m); })) return compound(from, last);
        if (call && !is("=") && !is(",")) return;
        while (take(",")) suffixed();
        want("="), list();
    }
    void block(bool ofLoop = false) {
        const Deeper deeper(*this);
        for (;;) {
            if (now().kind == Piece::end || is("end") || is("else") || is("elseif") || is("until")) return;
            if (take("return")) {
                if (now().kind != Piece::end && !is("end") && !is("else") && !is("elseif") && !is("until") && !is(";")) list();
                take(";");
                return;
            }
            const size_t from = at_;
            statement();
            if (!ofLoop || !loop_.back().goesOn) continue;
            Loop& mine = loop_.back();
            if (!mine.from) mine.from = from;
            else if (madeAt_ == from) mine.after.insert(mine.after.end(), made_.begin(), made_.end());
        }
    }
};

}  // namespace

bool luauToLua(const std::string& source, std::string* out, std::string* why) {
    try {
        *out = Script(cut(source)).run();
        return true;
    } catch (const Fault& f) {
        *why = "line " + std::to_string(f.line) + ": " + f.what;
        return false;
    }
}

std::vector<std::string> callsOf(const std::string& source, const std::string& root) {
    const std::vector<Piece> all = cut(source);
    std::vector<std::string> calls;
    std::set<std::string> known;                              // of calls
    std::map<std::pair<size_t, std::string>, size_t> looks;   // the names it only looks at, as a tree: where one is, the next step -> where that is
    std::vector<bool> ends(1);                                // one of these names ends there
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].kind != Piece::name || all[i].raw != root || (i && (all[i - 1].raw == "." || all[i - 1].raw == ":"))) continue;
        std::string chain = root;
        size_t at = i + 1;
        while (at + 1 < all.size() && all[at].raw == "." && all[at + 1].kind == Piece::name) chain += "." + all[at + 1].raw, at += 2;
        if (at == i + 1) continue;
        if (at < all.size() && (all[at].raw == "(" || all[at].raw == "{" || all[at].kind == Piece::text)) {
            if (known.insert(chain).second) calls.push_back(std::move(chain));
        } else {
            size_t node = 0;
            for (size_t step = i + 2; step < at; step += 2) {
                const auto [next, fresh] = looks.try_emplace({node, all[step].raw}, ends.size());
                if (fresh) ends.push_back(false);
                node = next->second;
            }
            ends[node] = true;
        }
        i = at - 1;
    }
    calls.erase(std::remove_if(calls.begin(), calls.end(), [&](const std::string& call) {  // it is one of them, or stands below one
        size_t node = 0;
        for (size_t from = root.size() + 1; from <= call.size();) {
            const size_t to = std::min(call.find('.', from), call.size());
            const auto next = looks.find({node, call.substr(from, to - from)});
            if (next == looks.end()) return false;
            if (ends[node = next->second]) return true;
            from = to + 1;
        }
        return false;
    }), calls.end());
    return calls;
}

bool callsWord(const std::string& source, const std::string& name) {
    const std::vector<Piece> all = cut(source);
    for (size_t i = 0; i + 1 < all.size(); ++i)
        if (all[i].kind == Piece::name && all[i].raw == name && (!i || (all[i - 1].raw != "." && all[i - 1].raw != ":")) && (all[i + 1].raw == "(" || all[i + 1].kind == Piece::text)) return true;
    return false;
}

}  // namespace lh::foreign
