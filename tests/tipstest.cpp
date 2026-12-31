// The game's tips in our look (menu/tips_core.h) in a made-up memory: the ring in which messages are handed in, what of a message is believed,
// which texts we may draw, and that the game's own box goes only after ours stood in a picture. With VINCO_GAME_EXE nothing more is tried here:
// that the places are where we look for them is imagetest's business.
#include "../menu/tips_core.h"

#include <cstring>
#include <functional>
#include <map>

#include "support/check.h"

using namespace vhtips;

namespace {
constexpr uint64_t kManagerAt = 0x200000000, kPlacesAt = 0x210000000, kTable = 0x1461C9A30, kMessages = 0x220000000, kLetters = 0x230000001;
struct Memory {
    std::map<uint64_t, uint8_t> bytes;
    int reads = 0, tearAt = -1;  // at this read the message below is given back
    uint64_t torn = 0;
    template <class T> void put(uint64_t at, T v) { uint8_t b[sizeof(T)]; std::memcpy(b, &v, sizeof(T)); for (size_t i = 0; i < sizeof(T); ++i) bytes[at + i] = b[i]; }
    void text(uint64_t at, const std::string& s) { for (size_t i = 0; i <= s.size(); ++i) bytes[at + i] = static_cast<uint8_t>(s.c_str()[i]); }
    uint32_t written = 0, room = 8;
    Memory(uint32_t from = 0, uint32_t places = 8) : written(from), room(places) {
        put<uint32_t>(kManagerAt + 0x1418, room), put<uint32_t>(kManagerAt + 0x141C, from), put<uint32_t>(kManagerAt + 0x1420, from), put<uint64_t>(kManagerAt + 0x1430, kPlacesAt);
    }
    uint64_t hand(uint32_t what, uint32_t kind, uint32_t number, const std::string& words, uint32_t label = 0, float seconds = 6.f) {
        const uint64_t message = kMessages + number * 0x100ull, letters = kLetters + number * 0x1000ull, place = kPlacesAt + (written & (room - 1)) * 0x18ull;
        put<uint64_t>(message, kTable), put<uint32_t>(message + 0x30, number), put<float>(message + 0x4C, seconds), put<uint32_t>(message + 0x58, label);
        put<uint64_t>(message + 0x60, words.empty() ? 0 : letters);
        if (!words.empty()) text(letters, words);
        put<uint32_t>(place, what), put<uint32_t>(place + 4, kind), put<uint64_t>(place + 8, message);
        put<uint32_t>(kManagerAt + 0x1420, ++written);
        return message;
    }
};
struct Get {
    Memory* m;
    template <class T> bool operator()(uint64_t at, T& out) const {
        if (++m->reads == m->tearAt) m->put<uint64_t>(m->torn, 0);
        uint8_t b[sizeof(T)];
        for (size_t i = 0; i < sizeof(T); ++i) { const auto f = m->bytes.find(at + i); if (f == m->bytes.end()) return false; b[i] = f->second; }
        return std::memcpy(&out, b, sizeof(T)), true;
    }
};
std::vector<Tip> look(Queue& q, Memory& m, bool* ok = nullptr) {
    std::vector<Tip> out;
    const bool is = q.look(kManagerAt, kTable, Get{&m}, out);
    if (ok) *ok = is;
    return out;
}

void ring() {
    Memory m(5);
    Queue q;
    bool ok = false;
    m.hand(1, 4, 1, "from before");
    check("ring: what lay there before the first look is none of ours", look(q, m, &ok).empty() && ok);
    m.hand(1, 4, 2, "Eat something after your workout", 0, 7.5f);
    const auto one = look(q, m);
    check("ring: a new tip, with its number, words and seconds", one.size() == 1 && one[0].number == 2 && one[0].text == "Eat something after your workout" && one[0].seconds == 7.5f && one[0].label == 0);
    check("ring: only once", look(q, m).empty());
    m.hand(1, 7, 3, "a hint"), m.hand(1, 11, 4, "a toast"), m.hand(2, 4, 5, "take it away"), m.hand(1, 4, 6, "", 0x1234);
    const auto mixed = look(q, m);
    check("ring: other kinds and other orders are left alone, a text as a number comes along", mixed.size() == 1 && mixed[0].number == 6 && mixed[0].label == 0x1234 && mixed[0].text.empty());
    for (uint32_t i = 10; i < 30; ++i) m.hand(1, 4, i, "many");
    const auto many = look(q, m);
    check("ring: more than it holds: the ones that are still in it", many.size() == 8 && many.front().number == 22 && many.back().number == 29, std::to_string(many.size()));
    check("ring: nothing lost of those that could be read", q.lost() == 0 && q.seen() == 10, std::to_string(q.seen()));
    Memory far(0xFFFFFFFEu);
    Queue w;
    look(w, far);
    for (uint32_t i = 1; i <= 4; ++i) far.hand(1, 4, i, "over the end of the counter");
    check("ring: its counter runs over", look(w, far).size() == 4);
}
void messages() {
    const auto after = [](const std::function<void(Memory&, uint64_t)>& change, unsigned lost, const char* what) {
        Memory m;
        Queue q;
        look(q, m);
        const uint64_t at = m.hand(1, 4, 9, "words");
        change(m, at);
        check(std::string("message: ") + what, look(q, m).empty() && q.lost() == lost);
    };
    after([](Memory& m, uint64_t at) { m.put<uint64_t>(at, 0x1461C9710); }, 1, "it does not begin as a tip does");
    after([](Memory& m, uint64_t at) { m.bytes.erase(at); }, 1, "its memory is gone");
    after([](Memory& m, uint64_t at) { m.put<uint32_t>(at + 0x30, 0); }, 1, "without a number");
    after([](Memory& m, uint64_t at) { m.put<uint64_t>(at + 0x60, 0); }, 1, "without words");
    after([](Memory& m, uint64_t at) { m.put<uint64_t>(at + 0x60, 0x44); }, 1, "words that lie nowhere");
    after([](Memory& m, uint64_t) { m.text(kLetters + 9 * 0x1000ull, std::string(700, 'x')); }, 1, "words without an end");
    after([](Memory& m, uint64_t) { m.put<uint64_t>(kPlacesAt + 8, 0x3); }, 1, "a pointer that is none");
    after([](Memory& m, uint64_t at) { m.torn = at, m.tearAt = m.reads + 16; }, 1, "given back while it is read");
    const auto not_ = [](const std::function<void(Memory&)>& change, const char* what) {
        Memory m;
        change(m);
        Queue q;
        bool ok = true;
        look(q, m, &ok), m.hand(1, 4, 9, "words");
        const bool none = look(q, m).empty();
        check(std::string("ring: ") + what, !ok && none);
    };
    not_([](Memory& m) { m.put<uint32_t>(kManagerAt + 0x1418, 0); }, "no room: not ours to read");
    not_([](Memory& m) { m.put<uint32_t>(kManagerAt + 0x1418, 12); }, "a room that is no power of two");
    not_([](Memory& m) { m.put<uint32_t>(kManagerAt + 0x1418, 65536); }, "a room larger than any");
    not_([](Memory& m) { m.put<uint64_t>(kManagerAt + 0x1430, 7); }, "places that lie nowhere");
    not_([](Memory& m) { m.bytes.clear(); }, "nothing readable");
    Memory m;
    Queue q;
    look(q, m), m.hand(1, 4, 1, "while a mission runs"), q.startAnew();
    check("ring: begun anew, what came meanwhile is not told", look(q, m).empty());
    m.hand(1, 4, 2, "odd time", 0, -3.f);
    const auto odd = look(q, m);
    check("message: a time that makes no sense is none", odd.size() == 1 && odd[0].seconds == 0.f);
}
void words() {
    std::string s;
    check("words: colours go", wordsOf("~b~Tipp:~s~ Benutze die Fitness-App", s) && s == "Tipp: Benutze die Fitness-App", s);
    check("words: a new line is a space", wordsOf("one~n~two\nthree", s) && s == "one two three", s);
    check("words: the picture of a key stays with the game", !wordsOf("Press ~INPUT_CONTEXT~ to train", s) && !wordsOf("~HC_0~ $5", s));
    check("words: torn or empty", !wordsOf("half ~b", s) && !wordsOf("", s) && !wordsOf("~b~~s~", s));
    const auto split = [](std::string text) { std::string head = "Good to know"; splitHead(head, text); return head + "|" + text; };
    check("words: the game's own headline", split("Tipp: Benutze die App") == "Tipp|Benutze die App");
    check("words: a colon in the sentence is none", split("You can do this: train") == "Good to know|You can do this: train" && split("Tip:") == "Good to know|Tip:" && split("No colon") == "Good to know|No colon");
}
void swapping() {
    Swap s;
    std::vector<uint32_t> cleared;
    std::vector<int> dropped;
    bool stands = false;
    const auto step = [&](uint64_t now) { s.step(now, [&](int) { return stands; }, [&](uint32_t n) { cleared.push_back(n); }, [&](int id) { dropped.push_back(id); }); };
    s.begin(41, 7, 1000), step(1000), step(1016);
    check("swap: ours does not stand yet, so the game's stays", cleared.empty() && dropped.empty() && s.waiting() == 1);
    stands = true, step(1032);
    check("swap: ours stands, the game's goes, once", cleared == std::vector<uint32_t>{41} && dropped.empty() && !s.waiting());
    step(1048);
    check("swap: and that was it", cleared.size() == 1);
    stands = false, s.begin(42, 8, 2000), step(4000);
    check("swap: ours waits for two seconds", s.waiting() == 1);
    step(4001);
    check("swap: it never came: ours is taken back, the game's stays", cleared.size() == 1 && dropped == std::vector<int>{8} && !s.waiting());
}
}  // namespace

int main() {
    ring(), messages(), words(), swapping();
    return vtest::finish("tipstest");
}
