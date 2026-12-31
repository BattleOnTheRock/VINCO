// What menu/save_core.h decides: which store goes back to what, which save was loaded, what may go. No game, no disk.
#include "../menu/save_core.h"

#include "support/check.h"

using namespace vhsave;

namespace {
State state(uint32_t no, int64_t minute, int64_t cash, const char* slot, const char* stamp, const char* text = "{}") {
    State s;
    s.no = no, s.at = {0, minute, cash, 500}, s.slot = slot, s.stamp = stamp, s.stores["bank"] = blobName(text);
    return s;
}
}  // namespace

int main() {
    std::vector<Part> parts;
    check("an empty text is an empty store", partsOf("", parts) && parts.empty() && partsOf(" \r\n", parts) && partsOf("{ }", parts) && partsOf("[]", parts));
    check("the entries, with braces and commas inside texts", partsOf("{\"a\" : {\"x\":[1,2,{\"y\":\"},\\\"\"}]}, \"b\\\"c\":\"1,2\" ,\"d\":-1.5e3}", parts) && parts.size() == 3 && parts[1].key == "b\\\"c" &&
                                                                    parts[2].value == "-1.5e3");
    for (const char* bad : {"{", "{\"a\"}", "{\"a\":}", "{\"a\":1", "{\"a\":1,}", "[1]", "7", "{\"a\":1}x", "{\"a\":[1}", "{\"a\":\"x}"}) check(std::string("no store: ") + bad, !partsOf(bad, parts) && parts.empty());
    check("settings", isSetting("cfg.volume") && isSetting("key.open") && isSetting("on.bank") && isSetting("cfg") && isSetting("bank.cfg") && isSetting("bank.cfg.x") && !isSetting("on_duty") && !isSetting("money") &&
                          !isSetting("config") && !isSetting("one"));
    check("a store goes back, its settings stay", alike(backTo("{\"money\":5,\"cfg.x\":1,\"home\":{\"a\":1}}", "{\"money\":9,\"cfg.x\":2,\"car\":true,\"on.y\":false}"), "{\"on.y\":false,\"home\":{\"a\":1},\"money\":5,\"cfg.x\":2}"));
    check("a mod that had nothing then", backTo("", "{\"money\":9}") == "{}" && backTo("", "") == "");
    check("a store that cannot be read is given back as it was", backTo("{\"a\":1}", "broken") == "{\"a\":1}");
    check("alike", alike("{\"a\":1,\"b\":2}", "{ \"b\":2, \"a\":1 }") && !alike("{\"a\":1}", "{\"a\":2}") && alike("[]", "{}") && !alike("{}", "x"));

    Book b;
    b.no = 7, b.here = 6;
    b.states = {state(5, 1000, 50, "u/SARC0015", "A", "{\"a\":1}"), state(6, 1030, 80, "u u/SARC0002", "B")};
    b.states[0].stores["better life"] = blobName("");
    b.states[1].left = true;
    Book r;
    const std::string text = writeBook(b);
    check("the list and back", readBook(text, r) && writeBook(r) == text && r.states[1].left && r.states[1].slot == "u u/SARC0002" && r.states[0].stores.count("better life"));
    bool cut = false;
    for (size_t i = 0; i < text.size(); ++i) cut = cut || readBook(text.substr(0, i), r);
    check("a list that is cut off anywhere is none", !cut);
    std::string other = text;
    other[text.find("1030")] = '2';
    check("a list with another number is none", !readBook(other, r));

    // ---- which save
    b = {};
    b.no = 3, b.here = 3;
    b.states = {state(1, 10000, 100, "u/SARC0003", "M", "1"), state(2, 10100, 400, "u/SARC0015", "old", "2"), state(3, 10130, 400, "u/SARC0015", "A", "3")};
    const Slots slots = {{"u/SARC0003", "M"}, {"u/SARC0015", "A"}};
    Found f = findSave(b, {0, 10003, 100, 500}, slots, true);
    check("the save by hand, by clock and money", f.what == Found::sure && f.states[0] == 1);
    f = findSave(b, {0, 10133, 400, 500}, slots, true);
    check("the autosave", f.what == Found::sure && f.states[0] == 3);
    f = findSave(b, {0, 10101, 400, 500}, slots, true);
    check("one that was written over is no longer meant", f.what != Found::sure);
    f = findSave(b, {0, 10101, 400, 500}, {{"u/SARC0003", "M"}, {"u/SARC0015", "old"}}, true);
    check("unless its files are back: a copy the player put there", f.what == Found::sure && f.states[0] == 2);
    f = findSave(b, {1, 10003, 100, 500}, slots, true);
    check("another character: asked", f.what == Found::ask && f.states[0] == 1);
    f = findSave(b, {0, 10003, 150, 500}, slots, true);
    check("other money: asked", f.what == Found::ask && f.states[0] == 1);
    f = findSave(b, {0, 55555, 400, 500}, slots, true);
    check("the money alone, and every save is known: asked", f.what == Found::ask && f.states[0] == 3);
    f = findSave(b, {0, 55555, 400, 500}, {{"u/SARC0003", "M"}, {"u/SARC0015", "A"}, {"u/SARC0004", "?"}}, true);
    check("the money alone, and there is a save nobody knows: that one", f.what == Found::none);
    f = findSave(b, {0, 55555, 1, 1}, slots, true);
    check("nothing fits", f.what == Found::none && f.states.empty());
    f = findSave(b, {0, 200, 0, 0}, slots, true);
    check("a new game", f.what == Found::fresh);
    b.states.push_back(state(4, 10134, 400, "u/SARC0004", "N", "4"));
    f = findSave(b, {0, 10134, 400, 500}, {{"u/SARC0003", "M"}, {"u/SARC0015", "A"}, {"u/SARC0004", "N"}}, true);
    check("saved by hand right after the autosave: the nearer one", f.what == Found::sure && f.states[0] == 4);
    f = findSave(b, {0, 10134, 400, 500}, {}, false);
    check("the same without the game's files: asked", f.what == Found::ask && f.states.size() >= 2 && f.states[0] == 4);
    for (State& s : b.states) s.stores = b.states[0].stores;
    f = findSave(b, {0, 10134, 400, 500}, {}, false);
    check("and not asked when they hold the same", f.what == Found::sure);
    b.states = {state(1, 10000, 100, "", "")};
    check("the game ended right after it saved: known by its clock and money", findSave(b, {0, 10001, 100, 500}, {{"u/SARC0015", "new"}}, true).what == Found::sure);
    b.states[0].left = true;
    check("what was put aside before a load is no save", findSave(b, {0, 10001, 100, 500}, {}, false).what == Found::none);
    check("the game goes on", goesOn({0, 100, 1, 1}, {0, 130, 9, 1}) && goesOn({0, 100, 1, 1}, {0, 99, 1, 1}) && !goesOn({0, 100, 1, 1}, {0, 90, 1, 1}));

    {  // the clock went on: a journey, or a later save
        const World at{0, 200, 70, 5};
        check("a later save from an earlier one", jumpedTo(at, {0, 195, 90, 5}, {0, 201, 70, 5}));
        check("the same money: only after a long jump", jumpedTo(at, {0, 150, 70, 5}, {0, 200, 70, 5}) && !jumpedTo(at, {0, 195, 70, 5}, {0, 201, 70, 5}));
        check("a journey to another time, or with other money", !jumpedTo(at, {0, 150, 90, 5}, {0, 230, 70, 5}) && !jumpedTo(at, {0, 150, 90, 5}, {0, 200, 71, 5}));
        check("back to the character of a save that lies behind", !jumpedTo(at, {1, 203, 9, 5}, {0, 203, 70, 5}) && !jumpedTo(at, {1, 200, 9, 5}, {0, 201, 70, 5}) && !jumpedTo(at, {0, 201, 90, 5}, {0, 202, 70, 5}));
        check("the save of this very minute, when the money is that of it", jumpedTo(at, {0, 200, 90, 5}, {0, 201, 70, 5}) && !jumpedTo(at, {0, 200, 70, 5}, {0, 201, 70, 5}));
        check("the save of the other character", jumpedTo({1, 200, 9, 5}, {0, 150, 70, 5}, {1, 200, 9, 5}) && !jumpedTo({1, 200, 70, 5}, {0, 150, 9, 5}, {0, 200, 70, 5}));
    }

    // ---- what may go
    b = {};
    Slots live;
    for (uint32_t i = 1; i <= 60; ++i) {
        const bool stays = i <= 10;
        const std::string stamp = "s" + std::to_string(i);
        b.states.push_back(state(i, i * 100, i, stays ? "hand" : "auto", stamp.c_str(), stamp.c_str()));
        if (stays || i == 60) live[stamp] = stamp;
        prune(b, live);
    }
    const auto has = [&](uint32_t no) { return b.find(no) != nullptr; };
    check("saves that are there stay, of the others the newest", has(1) && has(10) && has(60) && has(59) && has(52) && !has(51) && !has(20) && b.states.size() == 19, std::to_string(b.states.size()));
    prune(b, live, 5);
    check("too many: those without a save first, the newest stays", b.states.size() == 5 && has(60) && !has(59));
    prune(b, live, 40, 1);
    check("too large: the newest stays, whatever its size", b.states.size() == 1 && has(60));
    check("words", slotWords("a/b/SARC0007") == "save 8" && slotWords("SARC0015") == "autosave" && slotWords("") == "unknown" && clockWords(1440 * 3 + 65) == "01:05");
    {
        Book kept;
        kept.no = 9, kept.here = 7;
        const auto add = [&](uint32_t no, const char* slot, int64_t minute, int64_t cash, int64_t bank, size_t mods, bool left = false) {
            State s;
            s.no = no, s.slot = slot, s.at.minute = minute, s.at.cash = cash, s.at.bank = bank, s.left = left;
            for (size_t i = 0; i < mods; ++i) s.stores["mod" + std::to_string(i)] = "x";
            kept.states.push_back(s);
        };
        add(3, "saves/SARC0001", 65, 100, 5000, 2), add(4, "saves/SARC0015", 70, 9, 5000, 3), add(5, "", 80, 1, 1, 3), add(7, "saves/SARC0001", 125, 40, -1, 4), add(8, "saves/SARC0003", 130, 1, 2, 1, true),
            add(9, "saves/elsewhere", 1, 1, 1, 1);
        const auto lines = keptLines(kept);
        check("the page's list: one line a save, the newest state of it, the newest first", lines.size() == 2 && lines[0].slot == "save 2" && lines[0].clock == "02:05" && lines[0].mods == 4 &&
                                                                                               lines[1].slot == "autosave" && lines[1].clock == "01:10" && lines[1].mods == 3);
        check("the page's list: the money when it is known, and the one the game goes on from", lines.size() == 2 && lines[0].money == -1 && lines[0].here && lines[1].money == 5009 && !lines[1].here);
        check("the page's list: no more lines than wanted, none for an empty list", keptLines(kept, 1).size() == 1 && keptLines(Book{}).empty());
    }
    check("names of texts", isBlobName(blobName("")) && blobSize(blobName("12345")) == 5 && !isBlobName("states.txt") && !isBlobName("0123456789abcdef-") && !isBlobName("0123456789abcdef-1x"));
    return vtest::finish("savecoretest");
}
