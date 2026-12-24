// menu/text_core.h: hash, blanks, pieces, numbers, UTF-8, escapes, lines of a file. No game.
#include "../menu/text_core.h"

#include <windows.h>

#include "support/check.h"
#include "support/name_hash.h"
#include "support/temp_folder.h"

using namespace textcore;

namespace {

std::string shown(std::string_view s) {  // for the line of a failed check: every sign readable
    return "[" + escapeJson(s) + "]";
}
void same(std::string_view what, std::string_view is, std::string_view wanted) { check(what, is == wanted, shown(is) + ", not " + shown(wanted)); }
std::string joined(const std::vector<std::string>& all) {
    std::string out;
    for (const auto& one : all) out += "<" + one + ">";
    return out;
}
std::string joined(Lines lines) {  // number and text of every line that counts
    std::string out;
    for (std::string_view line; lines.next(line);) out += std::to_string(lines.number()) + "<" + std::string(line) + ">";
    return out;
}

void hashes() {
    static_assert(nameHash("adder") == 0xB779A091);  // also at compile time
    check("hash of adder", nameHash("adder") == 0xB779A091);
    check("hash of weapon_pistol", nameHash("weapon_pistol") == 0x1B06D571);
    check("hash of garage_01", nameHash("garage_01") == 0xB614395B);
    check("hash of slotid_vehicle_1", nameHash("slotid_vehicle_1") == 0x1142580E);
    check("hash of vehiclespec_vivanite_base_spec_item", nameHash("vehiclespec_vivanite_base_spec_item") == 0x42A39B7A);
    check("capitals count as small letters", nameHash("WEAPON_Pistol") == nameHash("weapon_pistol"));
    check("an empty text has the hash 0", nameHash("") == 0);
    static_assert(hashDone(hashOn(hashOn(0, "add"), "er")) == nameHash("adder"));
    check("in steps: the parts together give the whole", hashDone(hashOn(hashOn(hashOn(0, "WEAPON_"), ""), "pistol")) == 0x1B06D571);
    check("without the last step: the number of a line of speech", hashOn(0, "generic_greet") == 0x9C023ECA);
    bool same = true;  // every byte, compared with the one the tests have
    for (int c = 0; c < 256; ++c) {
        const std::string name{static_cast<char>(c), 'x', static_cast<char>(255 - c)};
        same = same && nameHash(name) == vtest::nameHash(name);
    }
    check("the tests' own hash gives the same for every sign", same && vtest::nameHash("adder") == 0xB779A091 && vtest::nameHash("") == 0);
    check("a large letter at the start", largeStart("barrier hut") == "Barrier hut" && largeStart("Tv") == "Tv" && largeStart("3d") == "3d" && largeStart("").empty() &&
                                             largeStart("\xC3\xA9t\xC3\xA9") == "\xC3\xA9t\xC3\xA9");
}

void pieces() {
    same("trim takes blanks, CR and LF off both ends", trim("\r\n  a b \r\n"), "a b");
    same("trim leaves tabs", trim(" \ta\t "), "\ta\t");
    same("trim with tabs on wish", trim(" \ta\t ", kBlanksAndTabs), "a");
    same("trim of nothing but blanks", trim(" \r\n "), "");
    same("small letters, A to Z only", lower("ABC \xC3\x89 xyZ"), "abc \xC3\x89 xyz");
    same("splitting an empty text gives one piece", joined(splitTabs("")), "<>");
    same("empty pieces count", joined(splitTabs("a\t\tb")), "<a><><b>");
    same("a separator at the end gives an empty piece", joined(splitTabs("a\t")), "<a><>");
    same("another separator", joined(splitTabs("a\x1F" "b c\x1F", '\x1F')), "<a><b c><>");
    const std::string line = "one\ttwo";
    const auto views = cells(line);
    check("cells point into the line", views.size() == 2 && views[1].data() == line.data() + 4 && views[1] == "two");
    same("a list without its blanks", joined(splitList("a, b ,c")), "<a><b><c>");
    same("empty parts of a list are left out", joined(splitList(" ,, a ,\t,")), "<a>");
    same("an empty list", joined(splitList("")), "");
}

void numbers() {
    uint64_t h = 7;
    check("hex with 0x", hexNumber("0xB779A091", h) && h == 0xB779A091);
    check("hex without, small letters", hexNumber("b779a091", h) && h == 0xB779A091);
    check("hex with 64 bits", hexNumber("0XFFFFFFFFFFFFFFFF", h) && h == UINT64_MAX);
    check("a lone 0 is a hex number", hexNumber("0", h) && h == 0);
    h = 7;
    for (const char* bad : {"", "0x", "12g", " 12", "12 ", "-1", "+1", "0x0x1", "10000000000000000"})
        check("no hex number: " + shown(bad), !hexNumber(bad, h) && h == 7);
    int n = 7;
    check("a whole number", wholeNumber("120", n) && n == 120);
    check("with a minus", wholeNumber("-2147483648", n) && n == INT32_MIN);
    check("with a plus", wholeNumber("+5", n) && n == 5);
    n = 7;
    for (const char* bad : {"", "-", "+", "+-5", "--5", "1.5", "1 ", " 1", "2147483648", "1x", "0x10"})
        check("no whole number: " + shown(bad), !wholeNumber(bad, n) && n == 7);
}

void letters() {
    same("small letters with accents", lowerLetters("ABC \xC3\x84rmel \xC3\x89\xC3\x9E\xC3\x80 xyZ"), "abc \xC3\xA4rmel \xC3\xA9\xC3\xBE\xC3\xA0 xyz");
    same("small ones and signs stay", lowerLetters("\xC3\xA4\xC3\x9F\xC3\x97\xC3\xB7\xC2\xB7\xE2\x82\xAC\xC4\xB1\xC4\xB0"), "\xC3\xA4\xC3\x9F\xC3\x97\xC3\xB7\xC2\xB7\xE2\x82\xAC\xC4\xB1\xC4\xB0");
    same("Polish", lowerLetters("\u0104\u0106\u0118\u0141\u0143\u00D3\u015A\u0179\u017B"), "\u0105\u0107\u0119\u0142\u0144\u00F3\u015B\u017A\u017C");
    same("Russian", lowerLetters("\u0410\u041F\u0420\u042F\u0401"), "\u0430\u043F\u0440\u044F\u0451");
    same("bytes that are no UTF-8", lowerLetters("A\xC3" "B\x84\xC3"), "a\xC3" "b\x84\xC3");
    {   // every letter that Windows makes small in these pages, and nothing else
        std::string wrong;
        for (unsigned c = 0x80; c < 0x460; ++c) {
            if (c == 0x130 || (c > 0x17F && c < 0x400)) continue;  // the Turkish I with a dot has another length; pages no language here uses
            wchar_t letter[2] = {static_cast<wchar_t>(c), 0};
            const std::string is = lowerLetters(fromWide(letter));
            CharLowerW(letter);
            if (is != fromWide(letter)) wrong += std::to_string(c) + " ";
        }
        check("the same small letters as Windows", wrong.empty(), wrong);
    }
    same("without the marks", plainLetters("\u00C4rmelhemd Gr\u00F6\u00DFe ALGOD\u00D3N \u0141\u00F3d\u017A c\u0153ur \u0401\u0436 \u20AC5"), "armelhemd grosse algodon lodz coeur \u0435\u0436 \u20AC5");
    same("... and what is no UTF-8 stays", plainLetters("\xC3" "b\x84\xC3"), "\xC3" "b\x84\xC3");
    {   // where Windows takes a letter apart into one of a to z and its marks, it is that one
        std::string wrong;
        for (unsigned c = 0xC0; c < 0x180; ++c) {
            const wchar_t letter[2] = {static_cast<wchar_t>(c), 0};
            wchar_t apart[8] = {};
            if (c == 0x130 || FoldStringW(MAP_COMPOSITE, letter, 1, apart, 8) < 2 || apart[0] > 0x7F) continue;
            const std::string is = plainLetters(fromWide(letter));
            if (is != lower(std::string(1, static_cast<char>(apart[0])))) wrong += std::to_string(c) + " ";
        }
        check("the same letters without marks as Windows", wrong.empty(), wrong);
    }
    const auto finds = [](const char* in, const char* typed) { return searchable(in).find(lowerLetters(typed)) != std::string::npos; };
    check("a name is found with its letters, large or small", finds("\u00C4rmelhemd", "\u00E4rmel") && finds("\u00C4rmelhemd", "\u00C4RMEL") && finds("Camisa de algod\u00F3n", "algod\u00F3n"));
    check("... and without the marks", finds("\u00C4rmelhemd", "armel") && finds("Camisa de algod\u00F3n", "algodon") && finds("Stra\u00DFe", "strasse"));
    check("a typed mark is meant", !finds("Armband", "\u00E4rm") && !finds("Algodon", "algod\u00F3n"));
    same("a text of a to z is there once", searchable("Navy Shirt"), "navy shirt");
    const auto one = [](uint32_t c) { std::string s; appendLetter(s, c); return s; };
    same("1 byte", one('A'), "A");
    same("2 bytes", one(0xE9), "\xC3\xA9");
    same("3 bytes", one(0x20AC), "\xE2\x82\xAC");
    same("4 bytes", one(0x1F600), "\xF0\x9F\x98\x80");
    same("half a pair is no letter", one(0xD83D), "\xEF\xBF\xBD");
    same("above the last letter", one(0x110000), "\xEF\xBF\xBD");
    bool there = true, back = true;
    for (uint32_t c = 1; c <= 0x10FFFF; ++c) {
        if (c >= 0xD800 && c <= 0xDFFF) continue;
        const std::string s = one(c);
        std::size_t at = 0;
        there = there && nextLetter(s, at) == c && at == s.size();
        back = back && s.size() == letterSize(s[0]) && cutLetters(s, s.size()) == s && cutLetters(s, s.size() - 1).empty();
    }
    check("every letter there and back", there);
    check("every letter whole or not at all", back);

    const auto read = [](std::string_view s) {
        std::string out;
        for (std::size_t at = 0; at < s.size();) out += std::to_string(nextLetter(s, at)) + " ";
        return out;
    };
    same("reading a text", read("a\xC3\xA9\xF0\x9F\x98\x80z"), "97 233 128512 122 ");
    same("a letter without its end", read("a\xC3"), "97 65533 ");
    same("an end without its letter", read("\xA9" "b"), "65533 98 ");
    same("written longer than allowed", read("\xC0\xAF"), "65533 65533 ");
    same("half a pair in UTF-8", read("\xED\xA0\x80"), "65533 65533 65533 ");
    std::size_t end = 1;
    check("nothing behind the end", nextLetter("a", end) == 0 && end == 1);

    std::string s = "a\xC3\xA9\xF0\x9F\x98\x80";
    dropLastLetter(s);
    same("the last letter off, 4 bytes", s, "a\xC3\xA9");
    dropLastLetter(s);
    same("the last letter off, 2 bytes", s, "a");
    dropLastLetter(s);
    dropLastLetter(s);
    same("nothing left to take off", s, "");
    s = "a\xA9";
    dropLastLetter(s);
    same("a broken byte goes alone", s, "a");

    same("wide text, a pair joined", fromWide(L"M\u00FC\xD83D\xDE00"), "M\xC3\xBC\xF0\x9F\x98\x80");
    bool good = true;
    same("wide text, lone halves", fromWide(L"\xDE00" L"a\xD83D", &good), "\xEF\xBF\xBD" "a\xEF\xBF\xBD");
    check("lone halves are told", !good);
    same("a path as UTF-8", utf8Path(L"C:\\Spiele\\M\u00FCller\\\u20AC.png"), "C:\\Spiele\\M\xC3\xBCller\\\xE2\x82\xAC.png");
    same("no path, no text", utf8Path({}), "");
    same("a path that is no text", utf8Path(L"C:\\a\xD83D.png"), "");
}

void names() {
    for (const std::string name : {"Café", "Menü", "Groß", "日本", "x😀", "é"}) {
        same("whole: " + name, cleanTypedName(name, 48), name);
        same("whole when it just fits: " + name, cleanTypedName(name, name.size()), name);
    }
    same("one byte too much ends inside the letter", cleanTypedName("Café", 4), "Caf");
    same("one byte too much, a plain letter", cleanTypedName("Menüs", 5), "Menü");
    same("cut inside 4 bytes", cleanTypedName("x😀", 4), "x");
    same("a cut leaves no blank at the end", cleanTypedName("ab cd", 3), "ab");
    same("signs of our files become a blank", cleanTypedName("a|b\tc\nd\x7F" "e", 48), "a b c d e");
    same("blanks at the ends go", cleanTypedName(" | a |", 48), "a");
    same("nothing but blanks", cleanTypedName(" \t|", 48), "");
    same("room for nothing", cleanTypedName("abc", 0), "");
    same("blanks in a row become one", cleanText("a  \r\n b", 48), "a b");
    same("a text may keep its |", cleanText("a|b", 48), "a|b");
    same("half a letter that was there before goes", cleanText("ab\xC3", 48), "ab");
}

void escapes() {
    std::string all;
    for (int i = 0; i < 256; ++i) all += static_cast<char>(static_cast<unsigned char>(i));
    all += '\\';  // and one at the end
    const std::string cell = escapeCell(all);
    check("a cell there and back, each byte once", unescapeCell(cell) == all);
    check("no tab and no line end in a cell", cell.find_first_of("\t\r\n") == std::string::npos);
    same("the four signs", escapeCell("a\\b\tc\nd\re"), "a\\\\b\\tc\\nd\\re");
    same("letters that look like an escape", unescapeCell(escapeCell("\\t")), "\\t");
    same("a backslash before anything else is dropped", unescapeCell("a\\qb"), "aqb");
    same("a single one at the end stays", unescapeCell("a\\"), "a\\");
    same("JSON", escapeJson("\"\\\b\f\n\r\t\x01\x1F/é"), "\\\"\\\\\\b\\f\\n\\r\\t\\u0001\\u001f/é");
}

void lines() {
    same("CR LF, LF, last line without an end", joined(Lines::of("a\r\nb\nc")), "1<a>2<b>3<c>");
    same("empty lines and notes are counted, not given", joined(Lines::of("# head\r\n\r\na\n\n#x\n b\n")), "3<a>6< b>");
    same("the mark in front is skipped", joined(Lines::of("\xEF\xBB\xBF" "a\nb")), "1<a>2<b>");
    same("the mark in front of a note", joined(Lines::of("\xEF\xBB\xBF# a\nb")), "2<b>");
    same("only one CR goes", joined(Lines::of("a\r\r\n")), "1<a\r>");
    same("a CR in the middle stays", joined(Lines::of("a\rb\n")), "1<a\rb>");
    same("an empty text", joined(Lines::of("")), "");
    same("only the mark", joined(Lines::of("\xEF\xBB\xBF")), "");
    Lines all = Lines::of("#n\n\nx");
    std::string raw;
    for (std::string_view line; all.raw(line);) raw += "<" + std::string(line) + ">";
    same("all lines on wish", raw, "<#n><><x>");
    Lines first = Lines::of("a\nb");
    std::string_view line;
    first.next(line);
    Lines second = first;  // a copy reads on by itself
    check("a copy goes on where the first one was", second.next(line) && line == "b" && first.next(line) && line == "b" && !first.next(line));

    const vtest::TempFolder folder("textcoretest");
    const auto file = folder.put(L"M\u00FC.tsv", "\xEF\xBB\xBF# note\r\nkey\tvalue\r\n");
    Lines read(file);
    check("a file is read", read.opened() && read.next(line) && line == "key\tvalue" && read.number() == 2 && !read.next(line));
    Lines none(folder.path() / "none.tsv");
    check("a missing file: no lines, no fault", !none.opened() && none.state() == filecore::Read::notThere && !none.next(line) && none.number() == 0);
    Lines empty(folder.put("empty.tsv", ""));
    check("an empty file is there", empty.opened() && !empty.next(line));
}

}  // namespace

int main() {
    hashes();
    pieces();
    numbers();
    letters();
    names();
    escapes();
    lines();
    return vtest::finish("textcoretest");
}
