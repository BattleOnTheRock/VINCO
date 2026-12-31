// The lookup of the languages (menu/lang.h, menu/lang_gaps.h) with a small table of its own, then the two real tables:
// whole texts, numbers, gaps, sentences one after the other, and no sentence that is half English.
//   langtest <source folder>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../menu/lang.h"
#include "../menu/vinco_ui.h"
#include "../menu/weaponlist.h"

static int g_bad = 0, g_checks = 0;
static void check(bool ok, const std::string& what) {
    ++g_checks;
    if (!ok) ++g_bad, std::printf("FAIL: %s\n", what.c_str());
}
static void says(const char* english, const char* expected) {
    const std::string got = vhlang::tr(std::string(english));
    check(got == expected, std::string(english) + "\n   got      " + got + "\n   expected " + expected);
}

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    const fs::path own = fs::temp_directory_path() / "vinco-langtest";
    fs::create_directories(own / "lang");
    {
        std::ofstream f(own / "lang" / "de.txt", std::ios::binary);
        f << "# a note => not a line\n"
             "Speed => Tempo\n"
             "On => An\n"
             "fast => schnell\n"
             "ON => AN\n"
             "Garage => Garage\n"
             "Garage: car => Garage: Auto\n"
             "Which car to copy. => Welches Auto kopiert wird.\n"
             "Locked until Labs is ON. => Gesperrt, bis Labs AN ist.\n"
             "Lua mods: # of # running => Lua-Mods: # von # laufen\n"
             "\\# seats => # Sitze\n"
             "{} found a wallet with ${} in it => {} fand eine Brieftasche mit {} $\n"
             "{} is with you => {} ist bei dir\n"
             "Turn it | Garage => HALLE\n"
             "{} and {} => {} und {}\n"
             "Parked (# parts{}). Save => Geparkt (# Teile{}). Speichern\n"
             ", # refused => , # abgelehnt\n"
             "Pay {1} to {2}? => {2} bekommt {1}?\n"
             "Pay {} to {}? => {2} bekommt {1}?\n"
             "One\\ntwo => Eins\\nzwei\n"
             "Bank: the copy failed ({}) - nothing changed => Bank: Kopie fehlgeschlagen ({}) - nichts ge\xC3\xA4ndert\n"
             "Bank: the copy failed because {}, nothing changed => Bank: Kopie fehlgeschlagen, weil {}, nichts ge\xC3\xA4ndert\n"
             "Next station => Nächster Halt\n"
             "{} is in use by another program => {} wird benutzt\n"
             "Lua mod {} waits: {} => Lua-Mod {} wartet: {}\n"
             "needs VINCO # or newer (this is #) => braucht VINCO # oder neuer (das hier ist #)\n"
             "Shop: too late - all is gone => Laden: zu spät - alles ist weg\n"
             "{}, set {} => {} setzt {}\n"
             "This way: {}, {} => Hier entlang: {}, {}\n"
             "Friends => Freunde\n"
             "Labs => Labore\n"
             "{} did not come. Is SETTINGS > Labs ON? => {} kam nicht. Ist OPTIONEN > Labs AN?\n"
             "Labs ON? => Labs AN?\n"
             "Good day => Guten Tag\n"
             "Clinic => Klinik\n"
             "{} is late: ${} fee => {}: zu sp\xC3\xA4t, ${} Geb\xC3\xBChr\n"
             "open bills $# => offene Rechnungen $#\n"
             "you may drive again => du darfst wieder fahren\n"
             "{} misses you => {} vermisst dich\n"
             "avg {} {}   top {} {} => Schnitt {} {}   max {} {}\n"
             "Rights: {}.{} => Rechte: {}.{}\n"
             "everything (no line in manifest.ini) => alles (keine Zeile in manifest.ini)\n"
             "Rights of the mod: {}. Last error: {} => Rechte des Mods: {}. Letzter Fehler: {}\n"
             "Tax => Steuer\n"
             "Parcel for {}{} => Paket f\xC3\xBCr {}{}\n"
             "{} said that {} goes on => {} sagt, dass {} weitergeht\n"
             "{} lies in mods\\{}. Speed: {} => {} liegt in mods\\{}. Tempo: {}\n";
    }
    constexpr size_t lines = 46;  // in the table above
    // A folder with a long path comes as \\?\C:\... (menu/folders.h), and then Windows takes the names below it as they are
    // written: the tables have to be found all the same.
    const fs::path deep = L"\\\\?\\" + (fs::path(own).make_preferred() / std::wstring(120, L'x') / std::wstring(120, L'y')).wstring();
    fs::create_directories(deep / L"lang");
    fs::copy_file(own / "lang" / "de.txt", deep / L"lang" / L"de.txt", fs::copy_options::overwrite_existing);
    vhlang::load(deep);
    check(deep.native().size() > 260 && vhlang::entries(vhlang::DE) == lines, "the tables of a long folder: " + std::to_string(vhlang::entries(vhlang::DE)) + " lines");
    fs::remove_all(L"\\\\?\\" + (fs::path(own).make_preferred() / std::wstring(120, L'x')).wstring());

    // A folder with letters that no code page of Windows has all of (Russian, Polish, Japanese): as narrow text its path throws.
    const fs::path letters = own / L"\x0418\x0433\x0440\x044B \x0142\x0105 \x65E5\x672C";
    fs::create_directories(letters / "lang");
    fs::copy_file(own / "lang" / "de.txt", letters / "lang" / "de.txt", fs::copy_options::overwrite_existing);
    vhlang::load(letters);
    check(vhlang::entries(vhlang::DE) == lines, "the tables of a folder with letters of many languages: " + std::to_string(vhlang::entries(vhlang::DE)) + " lines");
    std::unordered_map<std::string, std::string> alone;
    check(vhlang::loadFile(letters / "lang" / "de.txt", alone) == lines && alone.count("Speed"), "one table of such a folder: " + std::to_string(alone.size()) + " lines");
    fs::remove_all(letters);

    vhlang::load(own);
    check(vhlang::entries(vhlang::DE) == lines, "the tables of a usual folder: " + std::to_string(vhlang::entries(vhlang::DE)) + " lines");
    vhlang::current() = vhlang::DE;
    // whole texts, capitals, numbers
    says("Speed", "Tempo");
    says("NEXT STATION", "N\xC3\x84""CHSTER HALT");
    says("Lua mods: 3 of 16 running", "Lua-Mods: 3 von 16 laufen");
    says("4 seats", "4 Sitze");
    says("One\ntwo", "Eins\nzwei");
    says("1.4 km", "1.4 km");
    // label: value, paths and tails
    says("Speed: fast", "Tempo: schnell");
    says("Speed: 40 percent", "Tempo: 40 percent");
    says("Speed  [Lab]", "Tempo  [Lab]");
    says("Speed ...", "Speed ...");
    says("Speed...", "Tempo...");
    says("Garage: car: Which car to copy.", "Garage: Auto: Welches Auto kopiert wird.");
    says("Garage  \xE2\x80\xBA  Speed", "Garage  \xE2\x80\xBA  Tempo");
    says("Speed: cash, files, menu, on, off", "Tempo: cash, files, menu, on, off");
    says("Speed  \xC2\xB7  Garage  \xC2\xB7  Speed  \xC2\xB7  Garage  \xC2\xB7  Speed  \xC2\xB7  Zzz",
         "Tempo  \xC2\xB7  Garage  \xC2\xB7  Tempo  \xC2\xB7  Garage  \xC2\xB7  Tempo  \xC2\xB7  Zzz");  // a list of any length
    says("Garage: Speed  \xC2\xB7  Speed", "Garage: Tempo  \xC2\xB7  Tempo");
    {
        // The answers are remembered, and after 20,000 of them the memory starts again (texts with running numbers). What was handed out
        // before has to stay good all the same: "needs: " + tr(a) + tr(b) holds two answers at once, and so does every const char*.
        const std::string& kept = vhlang::tr(std::string("Garage: car: Which car to copy."));
        const char* const word = vhlang::tr("Next station");
        const std::string keptBefore = kept, wordBefore = word;
        for (int i = 0; i < 20100; ++i) (void)vhlang::tr(std::to_string(1000000 + i) + std::string(9 + i % 40, '0'));
        check(keptBefore == "Garage: Auto: Welches Auto kopiert wird." && kept == keptBefore && wordBefore == word, "a text that was handed out stays good when the memory of the answers starts again");
        says("Garage: car: Which car to copy.", "Garage: Auto: Welches Auto kopiert wird.");
    }
    says("Garage: Speed, Garage, $40", "Garage: Tempo, Garage, $40");  // entries with commas, all known
    says("Speed, or something else", "Speed, or something else");
    // sentences one after the other
    says("Which car to copy. Locked until Labs is ON.", "Welches Auto kopiert wird. Gesperrt, bis Labs AN ist.");
    says("Garage: car: Which car to copy. Locked until Labs is ON.", "Garage: Auto: Welches Auto kopiert wird. Gesperrt, bis Labs AN ist.");
    says("Which car to copy. Nobody translated this one.", "Which car to copy. Nobody translated this one.");
    // a text is cut at its first separator, not at the first one of a list of them
    says("Friends: Alma did not come. Is SETTINGS > Labs ON?", "Freunde: Alma kam nicht. Ist OPTIONEN > Labs AN?");
    // what somebody says stands in quotes
    says("\"Good day\"", "\"Guten Tag\"");
    says("Friends: \"Good day\"", "Freunde: \"Guten Tag\"");
    says("Friends: \"Good day to all of you\"", "Friends: \"Good day to all of you\"");
    // notices of a list, and sentences of different kinds: each in its own way
    says("Clinic is late: $15 fee", "Klinik: zu sp\xC3\xA4t, $15 Geb\xC3\xBChr");
    says("Clinic is late: $15 fee, Shop Seven is late: $15 fee, you may drive again", "Klinik: zu sp\xC3\xA4t, $15 Geb\xC3\xBChr, Shop Seven: zu sp\xC3\xA4t, $15 Geb\xC3\xBChr, du darfst wieder fahren");
    says("Clinic is late: $15 fee, and nobody translated this", "Clinic is late: $15 fee, and nobody translated this");
    says("Clinic: open bills $42. Friends: 3, Alma misses you. Garage: car. Speed: fast", "Klinik: offene Rechnungen $42. Freunde: 3, Alma vermisst dich. Garage: Auto. Tempo: schnell");
    // gaps: names stay, their order may change
    says("Buddy is with you", "Buddy ist bei dir");
    says("Buddy found a wallet with $15 in it", "Buddy fand eine Brieftasche mit 15 $");
    says("Pay $20 to Kim?", "Kim bekommt $20?");
    says("Buddy and Rex", "Buddy und Rex");
    // a piece that is only there sometimes
    says("Parked (12 parts, 2 refused). Save", "Geparkt (12 Teile, 2 abgelehnt). Speichern");
    says("Parked (12 parts). Save", "Geparkt (12 Teile). Speichern");
    says("Parked (12 parts, and that is why it is not with you). Save", "Parked (12 parts, and that is why it is not with you). Save");
    // no sentence that is half English
    says("ON: a few seconds later the car is back", "ON: a few seconds later the car is back");
    says("ON: fast", "AN: schnell");
    says("The guards and the dogs look for you", "The guards and the dogs look for you");
    says("Every car you ever drove in this town is with you", "Every car you ever drove in this town is with you");
    // but an aside in brackets may stay as it is: a reason in the words of Windows
    says("Bank: the copy failed (There is not enough space on the disk.) - nothing changed", "Bank: Kopie fehlgeschlagen (There is not enough space on the disk.) - nichts ge\xC3\xA4ndert");
    says("Bank: the copy failed (fast) - nothing changed", "Bank: Kopie fehlgeschlagen (schnell) - nichts ge\xC3\xA4ndert");
    says("Bank: the copy failed because there is no room on it, nothing changed", "Bank: the copy failed because there is no room on it, nothing changed");
    // the head of a sentence is no part of the name in it: "{} is in use ..." has more letters than "Lua mod {} waits: {}"
    says("cars.json is in use by another program", "cars.json wird benutzt");
    says("Lua mod Taxi waits: cars.json is in use by another program", "Lua-Mod Taxi wartet: cars.json wird benutzt");
    says("Speed: cars.json is in use by another program", "Tempo: cars.json wird benutzt");
    says("Taxi: cars.json is in use by another program", "Taxi: cars.json wird benutzt");
    // every version is one number
    says("needs VINCO 2.0.0 or newer (this is 1.0.0)", "braucht VINCO 2.0.0 oder neuer (das hier ist 1.0.0)");
    says("Lua mod Taxi waits: needs VINCO 2.0.0 or newer (this is 1.0.0)", "Lua-Mod Taxi wartet: braucht VINCO 2.0.0 oder neuer (das hier ist 1.0.0)");
    // a number behind a text that is known, and a unit, which is no word
    says("Shop: too late - all is gone - $500", "Laden: zu sp\xC3\xA4t - alles ist weg - $500");
    says("This way: Vice Beach, 1.2 km", "Hier entlang: Vice Beach, 1.2 km");
    // a unit alone in a gap: its number stands in the gap before it
    says("avg 45 kph   top 120 kph", "Schnitt 45 kph   max 120 kph");
    says("avg 45 mph   top 120 mph", "Schnitt 45 mph   max 120 mph");
    says("avg 45 more   top 120 less", "avg 45 more   top 120 less");
    // the first place where a gap can end is not the last one: the dot of manifest.ini is no end of a sentence
    says("Rights: everything (no line in manifest.ini).", "Rechte: alles (keine Zeile in manifest.ini).");
    says("Rights of the mod: cash, files. Last error: cars.json is in use by another program", "Rechte des Mods: cash, files. Letzter Fehler: cars.json wird benutzt");
    says("Speed: Rights: everything (no line in manifest.ini).", "Tempo: Rechte: alles (keine Zeile in manifest.ini).");
    says("Rights: whatever this mod asks for in its manifest.ini or not.", "Rights: whatever this mod asks for in its manifest.ini or not.");
    // but never inside a word: "Taxi" is not "Tax" and "i"
    says("Parcel for Taxi", "Paket f\xC3\xBCr Taxi");
    says("Parcel for Tax 3", "Paket f\xC3\xBCr Steuer 3");
    says("Parcel for Tax\xC3\xA9", "Paket f\xC3\xBCr Tax\xC3\xA9");
    // what Lua says about a fault is for the author of the mod: the sentence round it is translated, and only for that
    says("Rights of the mod: cash. Last error: main.lua:226: attempt to compare number with nil", "Rechte des Mods: cash. Letzter Fehler: main.lua:226: attempt to compare number with nil");
    says("Rights of the mod: cash. Last error: nobody knows what is wrong with it", "Rights of the mod: cash. Last error: nobody knows what is wrong with it");
    says("Rights of the mod: nobody knows what is wrong: main.lua:226: attempt to compare number with nil", "Rights of the mod: nobody knows what is wrong: main.lua:226: attempt to compare number with nil");
    // what stands behind a backslash is the name of a folder: never translated, however much it looks like a word or a sentence
    says("Tax lies in mods\\Tax. Speed: fast", "Steuer liegt in mods\\Tax. Tempo: schnell");
    says("Kim lies in mods\\fast. Speed: 3", "Kim liegt in mods\\fast. Tempo: 3");
    says("Kim lies in mods\\my own very little mod. Speed: fast", "Kim liegt in mods\\my own very little mod. Tempo: schnell");
    {  // a line that fits in very many ways and never well: given up in time
        std::string many = "Kim";
        for (int i = 0; i < 40; ++i) many += " said that he goes on";
        const auto t0 = std::chrono::steady_clock::now();
        says(many.c_str(), many.c_str());
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        check(ms < 250, "a text with very many ways to cut it takes " + std::to_string(ms) + " ms");
    }
    // what stays English is listed once, what is meant to be the same is not
    says("Garage", "Garage");
    vhlang::tr(std::string("Welches Auto")), vhlang::tr(std::string("Gesperrt, bis..."));  // a line and a shortened piece of what is drawn
    const std::string* meant = vhlang::named("Turn it", "Garage");
    check(meant && *meant == "HALLE" && !vhlang::named("Other row", "Garage"), "a word with two meanings follows its row");
    vhlang::tr(std::string("HALLE"));
    const std::string list = vhlang::missingList();
    check(list.find("Welches Auto") == std::string::npos && list.find("Gesperrt") == std::string::npos && list.find("HALLE") == std::string::npos, "a piece of a translation is not listed");
    check(list.find("The guards and the dogs look for you => ") != std::string::npos, "the list has what was shown in English");
    check(list.find("\nGarage => ") == std::string::npos, "a text that is the same in both languages is not listed");
    {  // the list says which language it is for and how many lines follow: it can be sent as it is
        const size_t at = list.find("\n# language: de (");
        size_t gaps = 0;
        for (size_t from = 0; (from = list.find(" => \n", from)) != std::string::npos; ++from) ++gaps;
        check(at != std::string::npos && list.find("), " + std::to_string(gaps) + (gaps == 1 ? " text of this session\n" : " texts of this session\n"), at) != std::string::npos && gaps > 0,
              "the list names its language and counts its lines");
        check(list.find("\n", at + 1) < list.find(" => \n"), "... before the first of them");
    }
    vhlang::current() = vhlang::EN;
    says("Speed", "Speed");
    std::error_code ec;
    fs::remove(own / "lang" / "de.txt", ec), fs::remove(own / "lang", ec), fs::remove(own, ec);

    // the real tables: they load, and a frame full of new texts is looked up fast enough
    if (argc > 1) {
        vhlang::load(argv[1]);
        std::vector<std::string> texts;
        for (int i = 0; i < 300; ++i) texts.push_back("A text no table has, number " + std::string(1 + i % 7, 'x') + std::to_string(i) + ": it stays as it is, and it is as long as a description. " + std::to_string(i * 7) + char('a' + i % 26));
        for (int lang : {vhlang::DE, vhlang::ES}) {
            vhlang::current() = lang;
            check(vhlang::entries(lang) > 8000, "the table loads");
            const auto t0 = std::chrono::steady_clock::now();
            for (const auto& t : texts) vhlang::tr(t);
            const double first = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 300;
            const auto t1 = std::chrono::steady_clock::now();
            for (int n = 0; n < 100; ++n)
                for (const auto& t : texts) vhlang::tr(t);
            const double again = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t1).count() / 30000;
            std::printf("%s: %zu lines, a new text %.0f us, a known one %.2f us\n", vhlang::kCode[lang], vhlang::entries(lang), first, again);
            check(first < 2000, "a new text takes less than 2 ms");
        }
        for (const char* head : {"Training", "Bank", "Wallet", "Garage"})  // the reasons of menu/game/ledger.cpp, its own and those of Windows
            for (const char* why : {"a file is not whole", "a file cannot be read", "There is not enough space on the disk."})
                for (int lang : {vhlang::DE, vhlang::ES}) {
                    vhlang::current() = lang;
                    const std::string text = std::string(head) + ": save backup failed (" + why + ") - nothing changed", got = vhlang::tr(text);
                    check(got.find("nothing changed") == std::string::npos && (why[0] != 'a' || got.find(why) == std::string::npos), text + " is translated (" + vhlang::kCode[lang] + "): " + got);
                }
        const struct { const char *english, *german, *spanish; } whole[] = {  // put together from pieces they had the wrong article
            {"Teleported to the waypoint", "Zum Wegpunkt teleportiert", "Teletransportado al punto de ruta"},
            {"Teleported to the waypoint (on the water)", "Zum Wegpunkt teleportiert (auf dem Wasser)", "Teletransportado al punto de ruta (sobre el agua)"},
            {"Teleported to the waypoint (sea level)", "Zum Wegpunkt teleportiert (Meereshöhe)", "Teletransportado al punto de ruta (nivel del mar)"},
            {"Teleported to the waypoint (nearest dry ground, 14 m)", "Zum Wegpunkt teleportiert (nächster trockener Boden, 14 m)", "Teletransportado al punto de ruta (suelo seco más cercano, 14 m)"},
            {"Auto-drive: not while the game loads or shows a scene", "Autopilot: nicht, während das Spiel lädt oder eine Szene zeigt", "Conducción automática: no mientras el juego carga o muestra una escena"},
        };
        for (const auto& w : whole) {
            vhlang::current() = vhlang::DE, says(w.english, w.german);
            vhlang::current() = vhlang::ES, says(w.english, w.spanish);
        }
        // What the Lua host says about a mod: each head before each reason (menu/lua/host.cpp).
        const struct { const char *english, *german, *spanish; } heads[] = {
            {"", "", ""},
            {"Lua mod Taxi waits: ", "Lua-Mod Taxi wartet: ", "Mod Lua Taxi: espera - "},
            {"Lua mod Taxi: could not start - ", "Lua-Mod Taxi: Start fehlgeschlagen - ", "Mod Lua Taxi: no pudo iniciarse - "},
            {"Lua mod Taxi: failed - ", "Lua-Mod Taxi: fehlgeschlagen - ", "Mod Lua Taxi: falló - "},
            {"Live reload: Taxi failed - ", "Neuladen beim Speichern: Taxi fehlgeschlagen - ", "Recarga en vivo: Taxi falló - "},
        }, reasons[] = {
            {"store.json is in use by another program", "store.json wird gerade von einem anderen Programm benutzt", "Otro programa está usando store.json"},
            {"needs VINCO 2.0.0 or newer (this is 1.0.0)", "braucht VINCO 2.0.0 oder neuer (das hier ist 1.0.0)", "necesita VINCO 2.0.0 o posterior (esta es la 1.0.0)"},
            {"was made for ViceHook 0.30.0, VINCO offers its functions up to 0.16.0", "wurde für ViceHook 0.30.0 gemacht, VINCO bietet dessen Funktionen bis 0.16.0", "se hizo para ViceHook 0.30.0; VINCO ofrece sus funciones hasta la 0.16.0"},
            {"min_vinco in its manifest.ini is not a version like 1.0.0: \"abc\"", "min_vinco in der manifest.ini ist keine Version wie 1.0.0: \"abc\"", "min_vinco en su manifest.ini no es una versión como 1.0.0: \"abc\""},
        };
        for (const auto& h : heads)
            for (const auto& r : reasons) {
                const std::string text = std::string(h.english) + r.english;
                vhlang::current() = vhlang::DE, says(text.c_str(), (std::string(h.german) + r.german).c_str());
                vhlang::current() = vhlang::ES, says(text.c_str(), (std::string(h.spanish) + r.spanish).c_str());
            }
        // What the mods put together from pieces, as the player reads it.
        const struct { const char *english, *german, *spanish; } mods[] = {
            {"Courier: delivered - $300 paid", "Kurier: zugestellt - $300 bezahlt", "Mensajería: entregado - $300 pagados"},
            {"Courier: delivered - $300 paid (parcel at 80 %)", "Kurier: zugestellt - $300 bezahlt (Paket bei 80 %)", "Mensajería: entregado - $300 pagados (paquete al 80 %)"},
            {"Courier: delivered - $300 paid (parcel at 80 %) - the tour brought $900", "Kurier: zugestellt - $300 bezahlt (Paket bei 80 %) - die Tour brachte $900", "Mensajería: entregado - $300 pagados (paquete al 80 %) - la ruta dejó $900"},
            {"Courier: delivered, but not paid - the game made no transaction - nothing added - the tour brought $900", "Kurier: zugestellt, aber nicht bezahlt - Das Spiel hat nichts gebucht - nichts hinzugefügt - die Tour brachte $900", "Mensajería: entregado, pero sin pagar - el juego no hizo la transacción - nada añadido - la ruta dejó $900"},
            {"Courier: too late - the customer cancelled - the tour brought $900", "Kurier: zu spät - der Kunde hat abgesagt - die Tour brachte $900", "Mensajería: demasiado tarde - el cliente canceló - la ruta dejó $900"},
            {"Taxi: $300 - 5 of 5 stars", "Taxi: $300 - 5 von 5 Sternen", "Taxi: $300 - 5 de 5 estrellas"},
            {"Taxi: $300 (with a $20 tip) - 5 of 5 stars", "Taxi: $300 (davon $20 Trinkgeld) - 5 von 5 Sternen", "Taxi: $300 (con $20 de propina) - 5 de 5 estrellas"},
            {"Taxi: \"All right, all right!\" $300 (with a $20 tip) - 5 of 5 stars", "Taxi: \"Schon gut, schon gut!\" $300 (davon $20 Trinkgeld) - 5 von 5 Sternen", "Taxi: \"¡Vale, vale!\" $300 (con $20 de propina) - 5 de 5 estrellas"},
            {"Taxi: shift over, $300 today (this fare still counts)", "Taxi: Schicht vorbei, heute $300 (diese Fahrt zählt noch)", "Taxi: fin del turno, hoy $300 (esta carrera aún cuenta)"},
            {"Fire service: the fire is out - $500 (with the right vehicle)", "Feuerwehr: Das Feuer ist aus - $500 (mit dem richtigen Fahrzeug)", "Bomberos: el fuego está apagado - $500 (con el vehículo adecuado)"},
            {"Bus: too late - the line was cancelled - $500 (with the right vehicle)", "Bus: zu spät - die Linie wurde gestrichen - $500 (mit dem richtigen Fahrzeug)", "Bus: demasiado tarde - la línea se canceló - $500 (con el vehículo adecuado)"},
            {"Bus: too late - the line was cancelled - not paid: local player or ped pool not readable", "Bus: zu spät - die Linie wurde gestrichen - nicht bezahlt: Spieler oder Ped-Pool nicht lesbar", "Bus: demasiado tarde - la línea se canceló - sin pagar: jugador o pool de peds no legible"},
            {"Buddy is at your heel", "Buddy ist bei Fuß", "Buddy va pegado a ti"},
            {"Rex goes for your target", "Rex geht auf dein Ziel los", "Rex va a por tu objetivo"},
            {"Rex is off fetching", "Rex holt gerade etwas", "Rex ha ido a buscar algo"},
            {"Come back here: where you were - without the car (experimental spawning is off)", "Rückkehr: wo du warst - ohne das Auto (experimentelles Spawnen ist aus)", "Regreso: donde estabas - sin el coche (la generación experimental está desactivada)"},
            {"soaked, light clothes", "durchnässt, leichte Kleidung", "empapado, ropa ligera"},
            {"Friends: Joe Smith does not want to hear from you any more", "Freunde: Joe Smith will nichts mehr von dir hören", "Amigos: Joe Smith no quiere saber más de ti"},
            {"Police: speeding, no valid licence, no insurance, $300. The car stays here", "Polizei: zu schnell gefahren, kein gültiger Führerschein, keine Versicherung, $300. Das Auto bleibt hier", "Policía: exceso de velocidad, sin permiso válido, sin seguro, $300. El coche se queda aquí"},
            {"Motor vehicle office: 12 points. Your licence is suspended for 7 days", "Zulassungsstelle: 12 Punkte. Dein Führerschein ist 7 Tage gesperrt", "Oficina de tráfico: 12 puntos. Tu permiso queda suspendido 7 días"},
            {"- A cold: stamina comes back 30 % slower", "- Erkältung: Ausdauer kommt 30 % langsamer zurück", "- Resfriado: la resistencia vuelve un 30 % más despacio"},
            {"80 kph, set 90 kph", "80 km/h, Soll 90 km/h", "80 km/h, objetivo 90 km/h"},
            {"This way: Marker, 1.2 km", "Hier entlang: Marker, 1.2 km", "Por aquí: Marcador, 1.2 km"},
            {"You are dying of thirst - it will kill you", "Du verdurstest - es wird dich umbringen", "Te mueres de sed - te matará"},
            {"Friends: Alma did not come. Is SETTINGS > Labs > experimental spawning ON?", "Freunde: Alma kam nicht. Ist OPTIONEN > Labs > experimentelles Spawnen AN?", "Amigos: Alma no vino. ¿Está activada AJUSTES > Labs > generación experimental?"},
            {"Friends: Alma: \"Good to see you\"", "Freunde: Alma: \"Schön, dich zu sehen\"", "Amigos: Alma: \"Me alegro de verte\""},
            {"Friends: Alma: \"Hungry? I know a place\". Ocean View, eight minutes", "Freunde: Alma: \"Hunger? Ich kenn da was\". Ocean View, acht Minuten", "Amigos: Alma: \"¿Hambre? Conozco un sitio\". Ocean View, ocho minutos"},
            {"Friends: Alma: \"I want to see something else than these streets\". The lighthouse, eight minutes", "Freunde: Alma: \"Ich will mal was anderes sehen als diese Straßen\". Der Leuchtturm, acht Minuten", "Amigos: Alma: \"Quiero ver algo más que estas calles\". El faro, ocho minutos"},
            {"Friends: Alma: \"That was good. See you\"", "Freunde: Alma: \"Das war gut. Bis bald\"", "Amigos: Alma: \"Ha estado bien. Nos vemos\""},
            {"Friends: Alma calls: \"Do you have time?\" Press the key for yes", "Freunde: Alma ruft an: \"Hast du Zeit?\" Drück die Taste für ja", "Amigos: Alma llama: \"¿Tienes tiempo?\" Pulsa la tecla para sí"},
            {"Buddy: heel", "Buddy: Bei Fuß!", "Buddy: ¡junto!"},
            {"Buddy", "Buddy", "Buddy"},
            {"Route arrows: the whole way", "Routenpfeile: der ganze Weg", "Flechas de ruta: todo el camino"},
            {"Route arrows: only near turns", "Routenpfeile: nur vor Abzweigungen", "Flechas de ruta: solo cerca de los giros"},
            {"Sleeping in your own good bed ...", "Du schläfst in deinem eigenen guten Bett ...", "Duermes en tu propia buena cama ..."},
            {"Sleeping at home ...", "Du schläfst zu Hause ...", "Duermes en casa ..."},
            {"Sleeping under a roof ...", "Du schläfst unter einem Dach ...", "Duermes bajo techo ..."},
            {"Sleeping in the car ...", "Du schläfst im Auto ...", "Duermes en el coche ..."},
            {"Sleeping in the street ...", "Du schläfst auf der Straße ...", "Duermes en la calle ..."},
            {"Sleeping in the rain ...", "Du schläfst im Regen ...", "Duermes bajo la lluvia ..."},
            {"Downtown, 12 minutes ...", "Downtown, 12 Minuten ...", "Downtown, 12 minutos ..."},
            {"RECORDING  5 checkpoints", "AUFZEICHNUNG  5 Kontrollpunkte", "GRABANDO  5 puntos de control"},
            {"P2/4   1:23.45   CP 3/10   LAP 1/3", "P2/4   1:23.45   KP 3/10   RUNDE 1/3", "P2/4   1:23.45   PC 3/10   VUELTA 1/3"},
            {"1:23.45   CP 3/10", "1:23.45   KP 3/10", "1:23.45   PC 3/10"},
            {"Economy: day 8. In $0, out $0, open bills $30. investments +$10", "Economy: Tag 8. Einnahmen $0, Ausgaben $0, offene Rechnungen $30. Geldanlagen +$10", "Economy: día 8. Ingresos $0, gastos $0, facturas pendientes $30. inversiones +$10"},
            {"Economy: day 4. In $0, out $0, open bills $0. investments -$1689", "Economy: Tag 4. Einnahmen $0, Ausgaben $0, offene Rechnungen $0. Geldanlagen -$1689", "Economy: día 4. Ingresos $0, gastos $0, facturas pendientes $0. inversiones -$1689"},
            {"Economy: day 2. In $0, out $0, open bills $115. Clinic is late: $15 fee", "Economy: Tag 2. Einnahmen $0, Ausgaben $0, offene Rechnungen $115. Klinik: überfällig, $15 Gebühr", "Economy: día 2. Ingresos $0, gastos $0, facturas pendientes $115. Clínica: atrasada, recargo de $15"},
            {"Economy: day 14. In $0, out $0, open bills $356. Living costs is late: $15 fee, Car insurance is late: $15 fee, you may drive again", "Economy: Tag 14. Einnahmen $0, Ausgaben $0, offene Rechnungen $356. Lebenskosten: überfällig, $15 Gebühr, Autoversicherung: überfällig, $15 Gebühr, Du darfst wieder fahren", "Economy: día 14. Ingresos $0, gastos $0, facturas pendientes $356. Gastos de vida: atrasada, recargo de $15, Seguro del coche: atrasada, recargo de $15, puedes volver a conducir"},
            {"Clinic: $980 paid", "Klinik: $980 bezahlt", "Clínica: $980 pagados"},
            {"Clinic: $220 paid, $980 open", "Klinik: $220 bezahlt, noch $980 offen", "Clínica: $220 pagados, $980 pendientes"},
            {"paid $50, still open $20", "$50 bezahlt, noch $20 offen", "$50 pagados, $20 pendientes"},
            {"a cast, late", "ein Gips, überfällig", "una escayola, atrasada"},
            {"rent, one week, late", "Miete, eine Woche, überfällig", "alquiler, una semana, atrasada"},
            {"Police: no boating licence, $300", "Polizei: kein Bootsführerschein, $300", "Policía: sin licencia de navegación, $300"},
            {"Police, hit and run, a person hurt: $350", "Polizei, Fahrerflucht, ein Mensch verletzt: $350", "Policía, fuga, una persona herida: $350"},
            {"Palmline Rail: $500 bought", "Palmline Rail: für $500 gekauft", "Palmline Rail: $500 comprados"},
            {"Put $1,000 into Savings?", "$1,000 in Sparbuch anlegen?", "¿Poner $1,000 en Ahorros?"},
            {"Buy Keys Energy for $500?", "Keys Energy für $500 kaufen?", "¿Comprar Keys Energy por $500?"},
            {"Money: open bills $42. Homes: 1, rent since last time $120", "Geld: offene Rechnungen $42. Wohnungen: 1, Miete seit dem letzten Mal $120", "Dinero: facturas pendientes $42. Casas: 1, alquiler desde la última vez $120"},
            {"Good morning: Money: open bills $42. Homes: 1, rent since last time $120", "Guten Morgen: Geld: offene Rechnungen $42. Wohnungen: 1, Miete seit dem letzten Mal $120", "Buenos días: Dinero: facturas pendientes $42. Casas: 1, alquiler desde la última vez $120"},
            {"Body: food 80 %, water 70 %, fitness 30, nerves frayed, a cold for 20 h. Wounds: Gunshot wound, leg, Broken leg, Cut, arm and more. Money: last day in $10, out $5, open bills $42, some are late, account frozen. Business: $50 made, $30 in the tills, 2 need goods. Street: unknown, 57 of 100 (+7). Friends: 3, Alma misses you. Homes: 1, rent since last time $120", "Körper: Essen 80 %, Wasser 70 %, Fitness 30, Nerven blank, noch 20 h erkältet. Wunden: Schusswunde, Bein, Gebrochenes Bein, Schnitt, Arm und mehr. Geld: letzter Tag: Einnahmen $10, Ausgaben $5, offene Rechnungen $42, manche sind überfällig, Konto eingefroren. Geschäfte: $50 verdient, $30 in den Kassen, 2 brauchen Ware. Straße: unbekannt, 57 von 100 (+7). Freunde: 3, Alma vermisst dich. Wohnungen: 1, Miete seit dem letzten Mal $120", "Cuerpo: comida 80 %, agua 70 %, forma 30, nervios de punta, resfriado 20 h más. Heridas: Herida de bala, pierna, Pierna rota, Corte, brazo y más. Dinero: último día: ingresos $10, gastos $5, facturas pendientes $42, algunas atrasadas, cuenta congelada. Negocios: $50 ganados, $30 en las cajas, 2 necesitan mercancía. Calle: desconocido, 57 de 100 (+7). Amigos: 3, Alma te echa de menos. Casas: 1, alquiler desde la última vez $120"},
            {"avg 45 kph   top 120 kph", "Schnitt 45 km/h   max 120 km/h", "media 45 km/h   máx 120 km/h"},
            {"avg 45 mph   top 120 mph", "Schnitt 45 mph   max 120 mph", "media 45 mph   máx 120 mph"},
            // the script manager about a mod (menu/platform_pages.inc)
            {"Old mod. By Somebody Else. Folder: scripts\\oldmod. State: running. Memory: 34 KB. Needs VINCO. Permissions: everything (no permissions line in manifest.ini).",
             "Old mod. Von Somebody Else. Ordner: scripts\\oldmod. Zustand: läuft. Speicher: 34 KB. Braucht VINCO. Rechte: alles (keine Zeile permissions in manifest.ini).",
             "Old mod. De Somebody Else. Carpeta: scripts\\oldmod. Estado: activo. Memoria: 34 KB. Necesita VINCO. Permisos: todo (sin línea permissions en manifest.ini)."},
            {"hello 1.0.0. By Kim. Folder: scripts\\hello. State: switched off. Memory: 34 KB. Needs 1.0.0. Permissions: none beyond the menu, timers, markers, the HUD and vh.store.",
             "hello 1.0.0. Von Kim. Ordner: scripts\\hello. Zustand: ausgeschaltet. Speicher: 34 KB. Braucht 1.0.0. Rechte: keine außer Menü, Timer, Marker, HUD und vh.store.",
             "hello 1.0.0. De Kim. Carpeta: scripts\\hello. Estado: desactivado. Memoria: 34 KB. Necesita 1.0.0. Permisos: ninguno aparte del menú, temporizadores, marcadores, el HUD y vh.store."},
            {"Taxi fares 0.4.0. Folder: scripts\\taxi. State: stopped by an error. Memory: 210 KB. Needs 1.0.0. Permissions: natives, spawn, cash, files. Last error: main.lua:226: attempt to compare number with nil",
             "Taxi fares 0.4.0. Ordner: scripts\\taxi. Zustand: durch einen Fehler gestoppt. Speicher: 210 KB. Braucht 1.0.0. Rechte: natives, spawn, cash, files. Letzter Fehler: main.lua:226: attempt to compare number with nil",
             "Taxi fares 0.4.0. Carpeta: scripts\\taxi. Estado: detenido por un error. Memoria: 210 KB. Necesita 1.0.0. Permisos: natives, spawn, cash, files. Último error: main.lua:226: attempt to compare number with nil"},
            {"Pet dog 0.3.0. By VINCØ. Folder: scripts\\pet. State: stopped by an error. Memory: 210 KB. Needs VINCO 1.0.0. Permissions: natives, spawn, cash. Last error: pet/main.lua:226: attempt to compare number with nil",
             "Pet dog 0.3.0. Von VINCØ. Ordner: scripts\\pet. Zustand: durch einen Fehler gestoppt. Speicher: 210 KB. Braucht VINCO 1.0.0. Rechte: natives, spawn, cash. Letzter Fehler: pet/main.lua:226: attempt to compare number with nil",
             "Pet dog 0.3.0. De VINCØ. Carpeta: scripts\\pet. Estado: detenido por un error. Memoria: 210 KB. Necesita VINCO 1.0.0. Permisos: natives, spawn, cash. Último error: pet/main.lua:226: attempt to compare number with nil"},
            {"Lua mod Taxi turned off: main.lua:226: attempt to compare number with nil", "Lua-Mod Taxi abgeschaltet: main.lua:226: attempt to compare number with nil", "Mod Lua Taxi desactivado: main.lua:226: attempt to compare number with nil"},
            {"bumped, written", "angerempelt, geschrieben", "empujón, por escrito"},
            {"You are starving - you lose health", "Du verhungerst - du verlierst Gesundheit", "Te mueres de hambre - pierdes salud"},
        };
        for (const auto& m : mods) {
            vhlang::current() = vhlang::DE, says(m.english, m.german);
            vhlang::current() = vhlang::ES, says(m.english, m.spanish);
        }
        // The folder of a mod is the one on the disk, also where its name is a word of the table.
        for (const char* folder : {"pet", "friends", "needs", "wanted", "weapon"})
            for (const char* by : {"", ". By VINCØ"})
                for (const char* end : {"running", "stopped by an error"})
                    for (int lang : {vhlang::DE, vhlang::ES}) {
                        vhlang::current() = lang;
                        check(vhlang::tr(std::string(folder)) != folder, std::string(folder) + " is a word of the table (" + vhlang::kCode[lang] + ")");
                        const std::string text = std::string("My mod 1.0") + by + ". Folder: scripts\\" + folder + ". State: " + end + ". Memory: 34 KB. Needs VINCO. Permissions: natives, spawn." +
                                                 (end[0] == 's' ? std::string(" Last error: ") + folder + "/main.lua:2: attempt to call a nil value" : std::string());
                        const std::string got = vhlang::tr(text);
                        check(got.find(std::string(lang == vhlang::DE ? "Ordner" : "Carpeta") + ": scripts\\" + folder + ". ") != std::string::npos, text + "\n   got      " + got);
                    }
        for (const char* t : {"MODS > Built-in", "SAVED CARS", "Time & weather", "Health", "Not wanted", "Revive"})
            for (int lang : {vhlang::DE, vhlang::ES}) {
                vhlang::current() = lang;
                check(vhlang::tr(std::string(t)) != t, std::string(t) + " is translated (" + vhlang::kCode[lang] + ")");
            }
        // The weapon page puts its rows together out of the headings of the weapon list.
        for (const char* title : vinco::arms::kShelfTitles)
            for (int lang : {vhlang::DE, vhlang::ES}) {
                vhlang::current() = lang;
                const std::string word = vhlang::tr(std::string(title)), english = title, code = std::string(" (") + vhlang::kCode[lang] + ")";
                check(word != english || english == "Revolvers", english + " is translated" + code);
                // Whole, in capitals and at full size: in the column of the weapon library and as the badge of a card (12 px in the Studio look).
                const std::string large = vhlang::detail::capitals(word);
                const vhhub::Rect card = vhui::cardRect(0);
                const float column = vhfont::width(large, 12.5f), badge = vhfont::width(large, 12.f);
                check(column <= vhui::kCategoryW - 20 - 18 - 10, large + " fits its row" + code + ": " + std::to_string(column));
                check(vhui::cardImageRect(card).x + 6 + badge + 16 <= card.x + card.w - 8, large + " fits on a card" + code + ": " + std::to_string(badge));
                for (const std::string& row : {english + " (12)", "Give all " + english, english + ": gave 3 of 4"}) {
                    const std::string shown = vhlang::tr(row);
                    check(shown != row && shown.find(word) != std::string::npos, row + " is translated" + code + ": " + shown);
                }
            }
        // Messages as the game's numbers make them: a piece that is missing, numbers below zero, codes of a fault. Whole, not in part.
        const struct { const char *shown, *de, *es; } made[] = {
            {"Garage: Vivanite is in the garage (12 parts). Save, reload and look in the garage; report what you see", "Vivanite steht in der Garage (12 Teile). Speichere", "Vivanite est\xC3\xA1 en el garaje (12 piezas). Guarda"},
            {"Garage: Vivanite is in the garage (10 parts, 2 refused). Save, reload and look in the garage; report what you see", "(10 Teile, 2 abgelehnt). Speichere", "(10 piezas, 2 rechazadas). Guarda"},
            {"Garage: Vivanite is in the garage (10 parts, car record NOT copied). Save, reload and look in the garage; report what you see", "(10 Teile, Fahrzeugeintrag NICHT kopiert). Speichere", "(10 piezas, ficha del coche NO copiada). Guarda"},
            {"Position -1234.50 -567.89 -7.00", "Position -1234.50 -567.89 -7.00", "Posici\xC3\xB3n -1234.50 -567.89 -7.00"},
            {"Position 1234.50 -567.89 7.00", "Position 1234.50 -567.89 7.00", "Posici\xC3\xB3n 1234.50 -567.89 7.00"},
            {"Interior id 42, name hash 0BADF00D at -1234.5 567.8 -9.0: no entity sets in the local list", "Innenraum-ID 42, Namens-Hash 0BADF00D bei -1234.5 567.8 -9.0: keine", "Interior con ID 42, hash del nombre 0BADF00D en -1234.5 567.8 -9.0: sin"},
        };
        for (const auto& m : made)
            for (int lang : {vhlang::DE, vhlang::ES}) {
                vhlang::current() = lang;
                const std::string got = vhlang::tr(std::string(m.shown));
                check(got.find(lang == vhlang::DE ? m.de : m.es) != std::string::npos, std::string(m.shown) + " (" + vhlang::kCode[lang] + ")\n   got      " + got);
            }
        check(vhlang::missingList().find("Position -1234.50") == std::string::npos, "a place with numbers below zero is known, also where the word is the same");
    }
    std::printf("%s: %d checks, %d failed\n", g_bad ? "FAIL" : "PASS", g_checks, g_bad);
    return g_bad ? 1 : 0;
}
