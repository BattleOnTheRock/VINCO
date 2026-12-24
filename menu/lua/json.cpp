// Values of Lua to JSON and back: for vh.json, the store and the events (SPEC 1.4). One writer, one reader.
#include "inside.h"

#include <charconv>
#include <cmath>
#include <string_view>

namespace lh {
namespace {

// ---- writing ----------------------------------------------------------------------------------------------------------------
struct Writer {
    lua_State* L;
    std::string& out;
    std::string* why;
    const size_t most;

    bool no(const char* reason) { return *why = reason, false; }
    bool fits() {
        if (out.size() <= most) return true;
        *why = "more than " + (most >> 20 ? std::to_string(most >> 20) + " MB" : std::to_string(most >> 10) + " KB");
        return false;
    }

    bool number(int i) {
        char text[40];
        if (lua_isinteger(L, i)) {
            const auto end = std::to_chars(text, text + sizeof text, lua_tointeger(L, i));
            return out.append(text, end.ptr), true;
        }
        const double v = lua_tonumber(L, i);
        if (!std::isfinite(v)) return no("inf or nan: JSON has no number for it");
        const auto end = std::to_chars(text, text + sizeof text, v, std::chars_format::general, 17);
        out.append(text, end.ptr);
        if (std::string_view(text, static_cast<size_t>(end.ptr - text)).find_first_of(".e") == std::string_view::npos) out += ".0";  // read back it is a float again
        return true;
    }
    void text(int i) {
        size_t length = 0;
        const char* bytes = lua_tolstring(L, i, &length);
        const std::string_view plain(bytes, length);
        if (std::none_of(plain.begin(), plain.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == '"' || c == '\\'; })) ((out += '"') += plain) += '"';
        else out += vhmods::jsonString(plain);
    }
    // Raw all the way: no code of a mod runs in here.
    bool table(int i, int deep) {
        if (deep > kJsonDepthMost) return no("more than 64 tables inside each other - does one hold itself?");
        luaL_checkstack(L, 4, "json");
        i = lua_absindex(L, i);
        lua_pushnil(L);
        if (!lua_next(L, i)) return out += "[]", true;
        if (lua_type(L, -2) == LUA_TSTRING) {
            out += '{';
            for (bool first = true;; first = false) {
                if (lua_type(L, -2) != LUA_TSTRING) return no("a table must be a list (1, 2, 3 ...) or have only texts as keys");
                if (!first) out += ',';
                text(-2);
                out += ':';
                if (!value(-1, deep)) return false;
                lua_pop(L, 1);
                if (!lua_next(L, i)) return out += '}', true;
            }
        }
        const lua_Unsigned length = lua_rawlen(L, i);
        lua_Unsigned entries = 0;
        do {
            if (!lua_isinteger(L, -2) || static_cast<lua_Unsigned>(lua_tointeger(L, -2)) - 1 >= length) return no("a table must be a list (1, 2, 3 ...) or have only texts as keys");
            ++entries;
            lua_pop(L, 1);
        } while (lua_next(L, i));
        if (entries != length) return no("a list with gaps: an entry between 1 and the last one is nil");
        out += '[';
        for (lua_Unsigned k = 1; k <= length; ++k) {
            if (k > 1) out += ',';
            lua_rawgeti(L, i, static_cast<lua_Integer>(k));
            if (!value(-1, deep)) return false;
            lua_pop(L, 1);
        }
        return out += ']', true;
    }
    bool value(int i, int deep) {
        // Tables that share tables: thirty of them, each holding the one before twice, would be written a billion times.
        if (!fits()) return false;
        switch (lua_type(L, i)) {
        case LUA_TNIL: return out += "null", true;
        case LUA_TBOOLEAN: return out += lua_toboolean(L, i) ? "true" : "false", true;
        case LUA_TNUMBER: return number(i);
        case LUA_TSTRING: return text(i), true;
        case LUA_TTABLE: return table(i, deep + 1);
        case LUA_TFUNCTION: return no("a function cannot be written as JSON");
        case LUA_TTHREAD: return no("a coroutine cannot be written as JSON");
        default: return no("an entity or a page cannot be written as JSON");
        }
    }
};

// ---- reading ----------------------------------------------------------------------------------------------------------------
struct Reader {
    lua_State* L;
    const std::string& in;
    size_t at = 0;
    std::string why;

    bool no(const char* reason, size_t where) { return at = where, why = reason, false; }
    bool no(const char* reason) { return no(reason, at); }
    char next() const { return at < in.size() ? in[at] : '\0'; }
    bool took(char c) { return at < in.size() && in[at] == c ? (++at, true) : false; }
    void blanks() {
        while (at < in.size() && (in[at] == ' ' || in[at] == '\t' || in[at] == '\n' || in[at] == '\r')) ++at;
    }
    bool word(const char* w) {
        size_t i = 0;
        while (w[i] && at + i < in.size() && in[at + i] == w[i]) ++i;
        if (w[i]) return no("not JSON");
        return at += i, true;
    }
    size_t digits() {
        const size_t from = at;
        while (at < in.size() && in[at] >= '0' && in[at] <= '9') ++at;
        return at - from;
    }
    bool number() {
        const size_t from = at;
        took('-');
        if (!digits()) return no("a digit is expected here");
        if (took('.')) digits();
        if (next() == 'e' || next() == 'E') {
            ++at;
            if (!took('+')) took('-');
            if (!digits()) return no("behind the e of a number a digit is expected");
        }
        const std::string text = in.substr(from, at - from);
        if (!lua_stringtonumber(L, text.c_str())) return no("this is no number", from);  // whole numbers beyond 64 bits come back as floats
        return true;
    }
    bool hex(uint32_t* out) {  // four digits
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i, ++at) {
            const char c = next();
            if (c >= '0' && c <= '9') v = v << 4 | static_cast<uint32_t>(c - '0');
            else if ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) v = v << 4 | static_cast<uint32_t>((c & 0xDF) - 'A' + 10);
            else return no("\\u wants four hex digits");
        }
        return *out = v, true;
    }
    static void utf8(std::string& to, uint32_t c) {
        if (c < 0x80) return void(to += static_cast<char>(c));
        if (c < 0x800) to += static_cast<char>(0xC0 | c >> 6);
        else if (c < 0x10000) (to += static_cast<char>(0xE0 | c >> 12)) += static_cast<char>(0x80 | (c >> 6 & 63));
        else ((to += static_cast<char>(0xF0 | c >> 18)) += static_cast<char>(0x80 | (c >> 12 & 63))) += static_cast<char>(0x80 | (c >> 6 & 63));
        to += static_cast<char>(0x80 | (c & 63));
    }
    bool escape(std::string& to) {  // behind the backslash
        const size_t from = at - 1;
        const char c = next();
        ++at;
        switch (c) {
        case '"': case '\\': case '/': return to += c, true;
        case 'b': return to += '\b', true;
        case 'f': return to += '\f', true;
        case 'n': return to += '\n', true;
        case 'r': return to += '\r', true;
        case 't': return to += '\t', true;
        case 'u': break;
        default: return no("JSON knows no such sign behind a backslash", from);
        }
        uint32_t code = 0, low = 0;
        if (!hex(&code)) return false;
        if (code >= 0xDC00 && code < 0xE000) return no("\\u: the second half of a pair without its first", from);
        if (code >= 0xD800 && code < 0xDC00) {
            if (!took('\\') || !took('u')) return no("\\u: the first half of a pair without its second", from);
            if (!hex(&low)) return false;
            if (low < 0xDC00 || low >= 0xE000) return no("\\u: the first half of a pair without its second", from);
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        return utf8(to, code), true;
    }
    bool text() {
        const size_t open = at++;
        size_t from = at;
        std::string whole;  // only used when there is an escape
        bool changed = false;
        for (;; ++at) {
            if (at >= in.size()) return no("the text that begins here has no closing quote", open);
            const char c = in[at];
            if (c == '"') break;
            if (static_cast<unsigned char>(c) < 0x20) return no("a line break or another control character inside a text: write it as \\n or \\u0000");
            if (c != '\\') continue;
            whole.append(in, from, at - from), changed = true;
            ++at;
            if (!escape(whole)) return false;
            from = at--;
        }
        if (changed) whole.append(in, from, at - from), lua_pushlstring(L, whole.data(), whole.size());
        else lua_pushlstring(L, in.data() + from, at - from);
        return ++at, true;
    }
    bool list(int deep) {
        ++at;
        lua_newtable(L);
        blanks();
        if (took(']')) return true;
        for (lua_Integer i = 1;; ++i) {
            if (!value(deep)) return false;
            lua_rawseti(L, -2, i);  // null leaves a hole
            blanks();
            if (took(']')) return true;
            if (!took(',')) return no("the list goes on without a comma, or its ] is missing");
        }
    }
    bool object(int deep) {
        ++at;
        lua_newtable(L);
        blanks();
        if (took('}')) return true;
        for (;;) {
            blanks();
            if (next() != '"') return no("a key in double quotes is expected here");
            if (!text()) return false;
            blanks();
            if (!took(':')) return no("a colon is expected behind the key");
            if (!value(deep)) return false;
            lua_rawset(L, -3);  // of two equal keys the later one wins
            blanks();
            if (took('}')) return true;
            if (!took(',')) return no("the object goes on without a comma, or its } is missing");
        }
    }
    bool value(int deep) {
        blanks();
        luaL_checkstack(L, 4, "json");
        if (at >= in.size()) return no("nothing left to read, but a value is still to come");
        switch (const char c = in[at]) {
        case '{': case '[':
            if (deep >= kJsonDepthMost) return no("more than 64 lists and objects inside each other");
            return c == '{' ? object(deep + 1) : list(deep + 1);
        case '"': return text();
        case 't': return word("true") && (lua_pushboolean(L, 1), true);
        case 'f': return word("false") && (lua_pushboolean(L, 0), true);
        case 'n': return word("null") && (lua_pushnil(L), true);
        default: return c == '-' || (c >= '0' && c <= '9') ? number() : no("not JSON");
        }
    }
};

}  // namespace

bool jsonWrite(lua_State* L, int index, std::string* out, std::string* why, size_t most) {
    out->clear();
    const int top = lua_gettop(L);
    Writer w{L, *out, why, most};
    const bool good = w.value(index, 0) && w.fits();
    lua_settop(L, top);
    return good;
}

bool jsonRead(lua_State* L, const std::string& text, std::string* why) {
    const int top = lua_gettop(L);
    Reader r{L, text, 0, {}};
    bool good = r.value(0);
    if (good) {
        r.blanks();
        if (r.at < text.size()) good = r.no("one value is allowed, and behind it there is more");
    }
    if (good) return true;
    lua_settop(L, top);
    if (why) *why = r.why + " (at byte " + std::to_string(r.at) + ")";
    return false;
}

}  // namespace lh
