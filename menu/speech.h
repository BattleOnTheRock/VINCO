// The game's own voices (2026-12-22): which lines there are and how one is asked for. Only lines the game has recorded, said by
// the game itself; nothing is cloned and no sound file is read. Used by vh.say (menu/lua/), the talk menu and the release test.
//
// The number of a line is the unfinished joaat of its name (the last mixing step is left out), so that the game can go on with
// "_01", "_02" ... for the takes. Proof: "generic_greet" gives 0x9C023ECA, the greeting that was heard in the game, and the finished
// hash of "generic_greet_01" to "_03" gives three sounds of that voice. All seven lines known so far have their name back that
// way. The other names here are candidates: GTA V's names, as two of the seven are among those. The release test's part "voices" tells
// which of them the people of this game know. docs/RECHERCHE-2026-12-22-STIMMEN.md has the whole story.
#pragma once
#include <cstdint>
#include <cstring>
#include <string_view>

#include "text_core.h"

namespace vhspeech {
constexpr uint32_t half(std::string_view name) { return textcore::hashOn(0, name); }  // joaat without its end
constexpr uint32_t full(std::string_view name) { return textcore::nameHash(name); }
struct Line { const char* say; const char* context; bool heard; };  // heard: played in the game, 2026-12-08 to 25
inline constexpr Line kLines[] = {
    {"greet", "generic_greet", true},          {"greet_friendly", "greet_friendly", true}, {"taunt", "challenge_threaten", true},
    {"thanks", "thanks_friendly", true},       {"bye", "goodbye_response", true},          {"insult", "insult_response", true},
    {"agree", "generic_agree", true},          {"cheer", "generic_agree", true},  // "cheer" is an older name of it, kept for older mods
    // GTA V's names, tried on two people and on Jason on 2026-12-24 and 25: nobody had those that say false
    {"hello", "generic_hi", false},            {"how_are_you", "generic_hows_it_going", false}, {"yes", "generic_yes", false},
    {"no", "generic_no", false},               {"whatever", "generic_whatever", false},    {"thank_you", "generic_thanks", false},
    {"curse", "generic_curse_med", true},     {"curse_loud", "generic_curse_high", true}, {"shocked", "generic_shocked_med", true},
    {"shocked_loud", "generic_shocked_high", true}, {"scared", "generic_frightened_med", false}, {"scared_loud", "generic_frightened_high", true},
    {"go_away", "get_out_of_here", true},     {"out_of_my_way", "generic_out_of_my_way", true}, {"provoke", "provoke_generic", false},
    {"bumped", "bump", true},                 {"beg", "gun_beg", false},                  {"call_police", "call_cops_threat", false},
    {"nice_car", "nice_car", false},           {"apology", "apology_no_trouble", false},   {"hit", "hit_by_player", false},
    {"dodge", "dodge", true},                 {"fight", "fight", true},                  {"goodbye", "generic_bye", false},
};
// More names to try, for the release test and to give a number its name back. None of them is confirmed in this game.
inline constexpr const char* kNames[] = {
    "thanks", "thanks_response", "thanks_neutral", "greet", "greet_response", "greet_neutral", "greet_flirty", "greet_hostile", "greet_cop",
    "greet_morning", "greet_evening", "generic_goodbye", "goodbye_friendly", "insult_friendly", "generic_insult", "insult_generic", "generic_insult_med",
    "generic_insult_high", "generic_disagree", "generic_taunt", "generic_curse", "generic_shocked", "generic_frightened", "generic_cheer",
    "generic_fuck_you", "generic_fuck_off", "generic_apology", "apology", "compliment", "compliment_response", "insult", "challenge_response",
    "challenge_accepted_generic", "bump_repeat", "provoke_bumped_into", "provoke_staring", "provoke_following", "chat_state", "chat_resp", "fight_cheer",
    "fight_run", "call_cops_commit", "car_hit_ped", "crash_generic", "gun_cool", "nice_car_shout", "nice_shot", "phone_call_cops", "scream_panic",
    "scream_terror", "see_weirdo", "shop_greet", "shop_goodbye", "shop_sell", "shop_browse", "shop_steal", "shop_holdup", "shop_scared", "won_dispute",
};
constexpr const char* nameOf(uint32_t context) {
    for (const Line& l : kLines) if (half(l.context) == context) return l.context;
    for (const char* n : kNames) if (half(n) == context) return n;
    return nullptr;
}
// What a mod may write: a line's short name, or the game's own name of a line (it has a "_" in it). 0: neither.
constexpr uint32_t find(std::string_view what) {
    for (const Line& l : kLines) if (what == l.say) return half(l.context);
    if (what.size() < 3 || what.size() > 63 || what.find('_') == what.npos) return 0;
    for (const char c : what) if (!(c == '_' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) return 0;
    return half(what);
}
// No voice has every line. The nearest one in meaning that somebody was heard to say (voices.tsv of 2026-12-24 and 25), 0: none.
struct Instead { const char* line; const char* next; };
inline constexpr Instead kInstead[] = {
    {"generic_greet", "greet_friendly"},             {"generic_hi", "greet_friendly"},                {"generic_hows_it_going", "greet_friendly"},
    {"generic_yes", "generic_agree"},                {"generic_thanks", "thanks_friendly"},           {"generic_bye", "goodbye_response"},
    {"goodbye_response", "goodbye_friendly"},        {"insult_response", "insult_generic"},           {"provoke_generic", "challenge_threaten"},
    {"generic_curse_med", "generic_curse_high"},     {"hit_by_player", "generic_curse_high"},         {"generic_shocked_med", "generic_shocked_high"},
    {"generic_frightened_med", "generic_frightened_high"}, {"gun_beg", "generic_frightened_high"},    {"generic_frightened_high", "generic_shocked_high"},
};
constexpr uint32_t instead(uint32_t context) {
    for (const Instead& i : kInstead) if (half(i.line) == context) return half(i.next);
    return 0;
}
// The request for PLAY_PED_AMBIENT_SPEECH_NATIVE, filled as the game's own scripts do. take: 1, 2, ... one
// recording of the line, -1 any. The game may look at it after the call, so each lives on for a second: eight lines, three tries each.
inline uint32_t& asked() { static uint32_t n = 0; return n; }  // how often: whoever speaks right after it speaks for us (game_people.inc)
inline uint64_t* request(uint32_t context, int take = -1) {
    ++asked();
    alignas(16) static uint64_t ring[24][16];
    static int at = 0;
    uint64_t* r = ring[at = (at + 1) % 24];
    memset(r, 0, sizeof(ring[0]));
    r[2] = context;
    r[3] = 0xA7D938A500000000ull | static_cast<uint32_t>(take);
    r[4] = 0x400000000ull, r[5] = 2, r[8] = 0x0001010100000002ull;
    return r;
}
}  // namespace vhspeech
