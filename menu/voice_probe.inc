// Release test, part "voices" (2026-12-22): which of the game's own lines people say when they are asked to (menu/speech.h).
// Up to two people from the street, a test person when there are too few, and your own character try line after line. For each
// one a "voice:" line in the log: asked, taken by the game, speaking after 200 ms, when it began, what it was, how long it took.
// All of them side by side in voices.tsv beside the report: which line the game plays for whom.
// Then: does stopping a line work, can a person be given another voice, and what do the people around you say by themselves.
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
bool g_doVoices = true, g_doMyVoice = false;
struct VoiceRun {
    bool set = false, taken = false, late = false, voiced = false;
    Ped who[3]{}, made[2]{};
    std::map<std::string, std::array<std::string, 3>> table;  // a line's name -> what came of it for each of the three
    std::string people;
    ULONGLONG began = 0;
    uint32_t said = 0;
    std::string spoke[3], silent[3];
    int known[3] = {}, tried[3] = {}, heard[3] = {};
    std::map<uint32_t, std::string> street;
    std::map<uint64_t, uint32_t> last;
} g_voiceRun;
uint32_t voiceNow(const Ped& p) { return static_cast<uint32_t>(AUDIO::_0x56C92433B5671DD7(p)); }  // the line playing now, 0: silent
std::string voiceName(uint32_t context) {
    const char* n = vhspeech::nameOf(context);
    return fmt("0x%08X ", context) + (n ? n : "(no name yet)");
}
bool voiceAsk(const Ped& p, uint32_t context) {
    return vh::invoke<BOOL>(0xD72BDB9D71FB0122ull, p, reinterpret_cast<Any>(vhspeech::request(context))) != FALSE;
}
void voiceGive(const Ped& p, const char* name) {  // SET_AMBIENT_VOICE_NAME, a name from its place in the program: this test shows whether it is right
    _UNNAMED::_0x86D46EAE7127A875(p, name ? static_cast<int>(vhspeech::full(name)) : 0);
    if (p == me()) g_voiceRun.voiced = name != nullptr;
}
void voicesSave() {  // after each person: there even when the game ends in the middle
    const VoiceRun& r = g_voiceRun;
    if (r.table.empty()) return;
    std::string out = r.people + "line\tgame's name\tnumber\theard before\tplays\tperson 1\tperson 2\tyou\n";
    const auto row = [&](const char* say, const char* name, bool heard) {
        const auto it = r.table.find(name);
        if (it == r.table.end()) return;
        int plays = 0;
        for (const auto& s : it->second) plays += s.rfind("plays", 0) == 0;
        out += std::string(say) + "\t" + name + fmt("\t0x%08X\t%s\t%s", vhspeech::half(name), heard ? "yes" : "", plays ? "YES" : "no");
        for (const auto& s : it->second) out += "\t" + (s.empty() ? std::string("not tried") : s);
        out += "\n";
    };
    for (const auto& l : vhspeech::kLines) if (std::string_view(l.say) != "cheer") row(l.say, l.context, l.heard);
    for (const char* n : vhspeech::kNames) row("", n, false);
    writeFileAtomic(g_folder / L"voices.tsv", out);
}
void voicesEnd() {
    VoiceRun& r = g_voiceRun;
    if (!r.set) return;
    voicesSave();
    if (r.voiced && me().valid()) voiceGive(me(), nullptr);
    for (int i = 0; i < 2; ++i) if (r.who[i].valid() && !(r.who[i] == r.made[0]) && !(r.who[i] == r.made[1]) && vhgs::talkReach(r.who[i])) vhgs::talkRelease(r.who[i]);
    for (Ped& p : r.made) clearAway(p);
    r = VoiceRun{};
}
const char* const kVoiceWho[3] = {"person 1", "person 2", "you"};
ULONGLONG voiceSlow() { return rehearsal() ? 8 : 1; }  // the rehearsal's clock runs through an answer between two frames
void addVoiceLine(int who, const char* name, bool heard, const char* note = "") {
    add(fmt("voices: %s, ", kVoiceWho[who]) + name, 4500 * voiceSlow(), [who, name, heard, note](ULONGLONG t) {
        VoiceRun& r = g_voiceRun;
        const Ped p = r.who[who];
        if (!alivePed(p)) return true;
        const uint32_t context = vhspeech::half(name);
        if (t == 0) {
            AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(p, 0);
            g_phase = 0, r.late = false, r.began = 0, r.said = 0;
            return false;
        }
        if (g_phase == 0) {  // silence first, then the request
            if (voiceNow(p) && t < 900 * voiceSlow()) return false;
            r.taken = voiceAsk(p, context);
            g_phase = static_cast<int>(t);
            return false;
        }
        const ULONGLONG since = t - static_cast<ULONGLONG>(g_phase);
        const uint32_t now = voiceNow(p);
        if (now && !r.began) r.began = since, r.said = now;
        if (since <= 260) r.late = now != 0;
        if (!r.began ? since < 800 * voiceSlow() : now && since < 3200 * voiceSlow()) return false;
        const bool same = r.began != 0;  // it speaks: the number the game gives back is its own for the line (seen on 2026-12-22: the same one for both people)
        line(fmt("voice: %s%s | %s | 0x%08X | taken %d | speaking after 200 ms %d | began %d ms | length %s%d ms | said ", kVoiceWho[who], note, name, context, r.taken, r.late,
                 r.began ? static_cast<int>(r.began) : -1, now ? ">" : "", r.began ? static_cast<int>(since - r.began) : 0) + (r.said ? voiceName(r.said) : std::string("nothing")));
        if (!*note)
            r.table[name][static_cast<size_t>(who)] = !r.taken && !r.began ? "refused" : !r.began ? "silent" : same ? fmt("plays, the game's number 0x%08X, after %d ms, %s%d ms long", r.said, static_cast<int>(r.began), now ? "over " : "", static_cast<int>(since - r.began))
                                                      : "another line: " + voiceName(r.said);
        if (*note) { if (r.began && same) r.spoke[who] += std::string(r.spoke[who].empty() ? "" : ", ") + name + note; }
        else {
            ++r.tried[who];
            if (r.began && same) ++r.known[who], r.heard[who] += heard;
            (r.began && same ? r.spoke : r.silent)[who] += std::string((r.began && same ? r.spoke : r.silent)[who].empty() ? "" : ", ") + name;
        }
        if (now) AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(p, 0);
        return true;
    });
}
void addVoices() {
    if (!nativeExists(0xD72BDB9D71FB0122ull) || !nativeExists(0x56C92433B5671DD7ull) || !nativeExists(0x90F124F047413F35ull)) {
        once("voices", [] { result(SKIP, "Voices", "the functions are not in this build of the game"); });
        return;
    }
    once("voices: who is there", [] {
        VoiceRun& r = g_voiceRun;
        setMenuOpen(false);
        r = VoiceRun{};
        r.set = true, r.who[2] = me();
        int n = 0;
        for (const Ped& p : peopleNearby(25.f, 16)) {
            if (n == 2 || !vhgs::talkFits(p)) continue;
            holdPerson(p);
            TASK::TASK_STAND_STILL(p, 240000);
            r.who[n++] = p;
        }
        if (n < 2 && g_pedRecords.empty() && g_catalogLogger) g_pedRecords = g_catalogLogger->Snapshot("ped");  // empty until the library was opened once
        for (const auto& rec : g_pedRecords) {
            if (n == 2) break;
            if (rec.model_id_kind != "spawn_key64" || rec.model_name.find("a_f_") == std::string::npos) continue;
            const uint64_t key = parseModelKey(rec.model_hash);
            // headings are radians in this game
            if (!key || !spawnPed(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(n ? -0.8f : 0.8f, 2.4f, 0.f)), ENTITY::GET_ENTITY_HEADING(me()) + 3.14159f, &r.made[n])) continue;
            if (!r.made[n].valid()) break;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(r.made[n], TRUE, TRUE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.made[n], TRUE);
            TASK::TASK_STAND_STILL(r.made[n], 240000);
            r.who[n] = r.made[n], ++n;
        }
        for (int i = 0; i < 3; ++i) r.people += "# " + std::string(kVoiceWho[i]) + ": " + (r.who[i].valid() ? personName(r.who[i]) + fmt(", voice 0x%08X", static_cast<uint32_t>(AUDIO::GET_AMBIENT_VOICE_NAME_HASH(r.who[i]))) : std::string("nobody")) + "\n";
        for (int i = 0; i < 3; ++i)
            line(fmt("voice: %s: ", kVoiceWho[i]) + (r.who[i].valid() ? personName(r.who[i]) + fmt(", voice object 0x%08X, street lines switched off %d", static_cast<uint32_t>(AUDIO::GET_AMBIENT_VOICE_NAME_HASH(r.who[i])),
                                                           AUDIO::IS_AMBIENT_SPEECH_DISABLED(r.who[i]) != FALSE) : std::string("nobody")));
    });
    once("voices: the people of the story", [] {  // our talk menu stays away from them (vhgs::storyPerson)
        int story = 0, street = 0, wrong = 0;
        std::string near_;
        for (const auto& rec : g_pedRecords) {
            if (rec.model_id_kind != "spawn_key64") continue;
            const bool is = vhgs::storyModel(parseModelKey(rec.model_hash));
            ++(is ? story : street);
            wrong += (rec.model_class == "story" && !is) || (rec.model_name.rfind("a_f_", 0) == 0 && rec.model_class != "story" && is);
        }
        for (const Ped& p : peopleNearby(25.f, 16)) line("voice: near: " + personName(p) + (vhgs::storyPerson(p) ? ", of the story: ours stays away" : ", of the street"));
        result(story > 100 && street > 100 && !wrong ? PASS : g_pedRecords.empty() ? SKIP : FAIL, "Story people keep the game's own talk", fmt("%d models of the story, %d of the street, %d wrong", story, street, wrong));
        line(fmt("voice: a conversation of the game runs now: %d", vhgs::conversationUp() ? 1 : 0));
    });
    wait(1200, "voices: they stand still");
    for (int who = 0; who < 3; ++who) {
        std::set<uint32_t> done;
        if (who < 2) once("voices: they stay where they are", [who] {  // ninety lines take longer than one order to stand still
            if (alivePed(g_voiceRun.who[who])) TASK::TASK_STAND_STILL(g_voiceRun.who[who], 240000);
        });
        for (const auto& l : vhspeech::kLines) if (done.insert(vhspeech::half(l.context)).second) addVoiceLine(who, l.context, l.heard);
        if (who != 1) for (const char* n : vhspeech::kNames) if (done.insert(vhspeech::half(n)).second) addVoiceLine(who, n, false);
        once("voices: what came of it", [who] {
            VoiceRun& r = g_voiceRun;
            voicesSave();
            if (!r.who[who].valid()) return result(SKIP, fmt("Voices: %s", kVoiceWho[who]), "nobody there");
            // the seven lines were heard from street people and partly from the main characters: some must answer
            result(r.heard[who] >= (who == 2 ? 2 : 4) ? PASS : who == 2 ? LOOK : FAIL, fmt("Voices: %s", kVoiceWho[who]),
                   fmt("%d of %d lines, %d of the 7 known ones. Said: ", r.known[who], r.tried[who], r.heard[who]) + r.spoke[who] + ". Silent: " + r.silent[who]);
        });
    }
    // every line a mod can ask for by a short name, and those our own mods ask for by the game's name
    once("voices: which lines anybody says", [] {
        const auto& table = g_voiceRun.table;
        std::string says, never;
        int yes = 0, no = 0;
        std::set<std::string> done;
        const auto look = [&](const char* name) {
            const auto it = table.find(name);
            if (it == table.end() || !done.insert(name).second) return;
            bool plays = false;
            for (const auto& s : it->second) plays |= s.rfind("plays", 0) == 0;
            ++(plays ? yes : no);
            (plays ? says : never) += std::string((plays ? says : never).empty() ? "" : ", ") + name;
        };
        for (const auto& l : vhspeech::kLines) look(l.context);
        for (const char* n : {"greet_evening", "provoke_bumped_into", "shop_scared", "nice_car_shout"}) look(n);  // the part People answer
        if (!yes && !no) return result(SKIP, "Voices: the lines our mods use", "nobody was asked");
        result(!yes ? FAIL : no ? LOOK : PASS, "Voices: the lines our mods use", fmt("%d said by somebody, %d by nobody (voices.tsv has every line). Said: ", yes, no) + says + ". Never: " + (never.empty() ? "none" : never));
    });
    // stopping a line
    add("voices: stopping a line", 4000 * voiceSlow(), [](ULONGLONG t) {
        const Ped p = g_voiceRun.who[0];
        if (!alivePed(p)) return result(SKIP, "Voices: stopping a line", "nobody there"), true;
        if (t == 0) return voiceAsk(p, vhspeech::half("generic_greet")), false;
        if (!g_phase) {
            if (!voiceNow(p)) return t > 1500 * voiceSlow() && (result(SKIP, "Voices: stopping a line", "the person did not speak"), true);
            AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(p, 0);
            g_phase = static_cast<int>(t);
            return false;
        }
        const int since = static_cast<int>(t) - g_phase;
        if (voiceNow(p) && since < 1000) return false;
        result(since < 300 || (rehearsal() && since < 1000) ? PASS : LOOK, "Voices: stopping a line", fmt("silent %d ms after the call", since));
        return true;
    });
    // another voice: person 1 first, then your own character. Only when that row is on
    if (nativeExists(0x86D46EAE7127A875ull) && g_doMyVoice) {
        for (const int who : {0, 2})
            for (const char* name : {"jason", "lucia"}) {
                once(fmt("voices: %s, now with the voice ", kVoiceWho[who]) + name, [who, name] {
                    const Ped p = g_voiceRun.who[who];
                    if (!alivePed(p)) return;
                    const uint32_t before = static_cast<uint32_t>(AUDIO::GET_AMBIENT_VOICE_NAME_HASH(p));
                    voiceGive(p, name);
                    line(fmt("voice: %s, given the voice %s 0x%08X: voice object 0x%08X before, 0x%08X now", kVoiceWho[who], name, vhspeech::full(name), before,
                             static_cast<uint32_t>(AUDIO::GET_AMBIENT_VOICE_NAME_HASH(p))));
                    g_voiceRun.spoke[who].clear();
                });
                for (const char* n : {"greet_friendly", "thanks_friendly", "generic_agree", "generic_greet"}) addVoiceLine(who, n, false, *name == 'j' ? " as jason" : " as lucia");
                once(fmt("voices: %s, what came of ", kVoiceWho[who]) + name, [who, name] {
                    const std::string& said = g_voiceRun.spoke[who];
                    result(said.empty() ? FAIL : LOOK, fmt("Voices: %s with the voice ", kVoiceWho[who]) + name, said.empty() ? "silent" : said + " (was it the right voice?)");
                });
            }
        once("voices: your own again", [] {
            voiceGive(me(), nullptr);
            line(fmt("voice: you, own voice again: voice object 0x%08X", static_cast<uint32_t>(AUDIO::GET_AMBIENT_VOICE_NAME_HASH(me()))));
        });
    }
    // what people say by themselves
    add("voices: listening to the street", 21000, [](ULONGLONG t) {
        VoiceRun& r = g_voiceRun;
        static ULONGLONG next = 0;
        if (t == 0) next = 0;
        if (t >= next) {
            next = t + 400;
            for (const Ped& p : peopleNearby(25.f, 10)) {
                const uint32_t c = static_cast<uint32_t>(AUDIO::_GET_LAST_PLAYED_SPEECH_FOR_PED(p));
                uint32_t& was = r.last[p.a ^ (p.b * 0x9E3779B97F4A7C15ull)];
                if (!c || c == was) continue;
                was = c;
                if (r.street.emplace(c, personName(p)).second) line("voice: street " + voiceName(c) + " | " + personName(p));
            }
        }
        if (t < 20000) return false;
        result(r.street.empty() ? LOOK : PASS, "Voices: the street", fmt("%d different lines heard in 20 s, in the log as \"voice: street\"", static_cast<int>(r.street.size())));
        voicesEnd();
        return true;
    });
}
