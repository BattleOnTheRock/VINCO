// Languages from files (menu/lang_list.h, letters.h): what a good file gives, what is wrong with a bad one, a folder that changes while
// somebody watches it, capitals and widths in other writings, and the pages of the launch screen that let one choose. Then the samples in
// tests/lang through the menu's own lookup.
//   langfilestest <source folder> <work folder> [folder for a sheet of all writings, painted by the hook's painter]
#include <cstdio>
#include <fstream>

#include "paint_harness.h"
#include "../menu/launch_files.h"
#include "../menu/lang.h"
#include "../menu/vinco_ui.h"

namespace fs = std::filesystem;
namespace ui = vhlaunchui;
static int g_bad = 0, g_checks = 0;
static void check(bool ok, const std::string& what) {
    ++g_checks;
    if (!ok) ++g_bad, std::printf("FAIL: %s\n", what.c_str());
}
static void same(const std::string& got, const std::string& wanted) { check(got == wanted, "got \"" + got + "\", wanted \"" + wanted + "\""); }
static void put(const fs::path& file, const std::string& text) { std::ofstream(file, std::ios::binary) << text; }

static void letters() {
    same(vhletters::capitals("za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87 g\xC4\x99\xC5\x9Bl\xC4\x85 ja\xC5\xBA\xC5\x84"), "ZA\xC5\xBB\xC3\x93\xC5\x81\xC4\x86 G\xC4\x98\xC5\x9AL\xC4\x84 JA\xC5\xB9\xC5\x83");  // zażółć gęślą jaźń
    same(vhletters::capitals("p\xC5\x99\xC3\xADli\xC5\xA1 \xC5\xBElu\xC5\xA5ou\xC4\x8Dk\xC3\xBD k\xC5\xAF\xC5\x88"), "P\xC5\x98\xC3\x8DLI\xC5\xA0 \xC5\xBDLU\xC5\xA4OU\xC4\x8CK\xC3\x9D K\xC5\xAE\xC5\x87");  // příliš žluťoučký kůň
    same(vhletters::capitals("i\xC4\xB1", true), "\xC4\xB0I");  // Turkish: the i keeps its dot, the one without has none
    same(vhletters::capitals("i\xC4\xB1", false), "II");
    same(vhletters::capitals("\xD0\xB6\xD1\x91\xD1\x97"), "\xD0\x96\xD0\x81\xD0\x87");  // жёї
    same(vhletters::capitals("\xCE\xAC\xCF\x82"), "\xCE\x91\xCE\xA3");                  // άς: capitals have no accent, both sigmas are one
    same(vhletters::capitals("Stra\xC3\x9F" "e \xC3\xA4"), "STRA\xC3\x9F" "E \xC3\x84");  // as before
    check(vhletters::count("\xD0\xB6\xD1\x91" "a") == 3 && vhletters::first("\xD0\xB6\xD1\x91" "a", 2) == "\xD0\xB6\xD1\x91", "letters are counted, not bytes");
    // Nothing is measured as "unknown letter" (0.6): neither a whole writing nor one letter of the ones most used.
    const float a = vhfont::width("aaaaaaaaaa", 1.f), zhe = vhfont::width("\xD0\xB6", 1.f), i = vhfont::width("\xC4\xB1", 1.f);
    check(zhe > a / 10.f && i < a / 14.f, "a Cyrillic zh is wide, a Turkish i narrow");
    // A Russian line holds as many letters as an English one of the same number (its bytes are twice as many).
    std::string line;
    for (int n = 0; n < 12; ++n) line += "\xD0\xB4\xD0\xBE\xD0\xBC ";
    check(vhhub::wrapText(vhlang::Shown{line}, 48, 9).size() == 1, "48 letters fit into a line for 48");
}

static void oneFile() {
    using namespace vhlang::files;
    std::map<std::string, std::string> got;
    const auto each = [&got](std::string&& e, std::string&& o) { got[e] = o; };
    Seen s = read("\xEF\xBB\xBF# My notes\r\n#  Language:  Polski \r\nBack => Wstecz\r\nHome => \r\n# days => # dni\r\n\\# days => # dni\r\n# of # => tylko #\r\n{} is here => tu jest\r\nTwo\\nlines => Dwie\\nlinie\r\nContinue => Dalej\r\nnonsense\r\n", each);
    check(!s.fault && s.name == "Polski" && s.go == "Dalej", "a good file with a mark at its start and Windows line ends");
    check(s.texts == 4 && got["Back"] == "Wstecz" && got["# days"] == "# dni" && got["Two\nlines"] == "Dwie\nlinie" && !got.count("Home"), "its texts, " + std::to_string(s.texts));
    check(s.odd == 1 && !got.count("{} is here"), "a line without its {} is left out");
    check(std::string(read("Back => Wstecz\n", each).fault).find("name is missing") != std::string::npos, "no name");
    check(read("notes of mine\nnothing else\n", each).fault && !read("notes of mine\n", each).meant, "any other text file is no language and not worth a message");
    check(read("# language: Polski\n", each).fault != nullptr, "a name alone");
    check(std::string(read("# language: Polski\nBack => Wr\xF3\xE6\n", each).fault).find("UTF-8") != std::string::npos, "an old code page");
    check(read(std::string("\xFF\xFE#\0 \0", 6), each).fault != nullptr, "UTF-16");
    check(read(std::string(kLargest + 1, 'x'), each).fault != nullptr, "too large");
    for (const char* good : {"pl", "tr", "fil", "pt-br", "zh-hans"}) check(goodCode(good), good);
    for (const char* bad : {"", "p", "polish", "readme", "pl-", "pl_pl", "PL"}) check(!goodCode(bad), std::string("no code: ") + bad);
}

static void folder(const fs::path& dir) {
    std::error_code ec;
    fs::remove_all(dir, ec), fs::create_directories(dir);
    vhlang::Languages all;
    using vhlang::Languages;
    check(Languages::sign(dir).empty() && all.look(dir).changed.empty() && all.choices().size() == 3, "an empty folder: the built-in three");
    put(dir / "de.txt", "Back => Zur\xC3\xBC" "ck\n"), put(dir / "notes.md", "x"), put(dir / "liesmich.txt", "nothing\n");
    auto news = all.look(dir);
    check(news.changed.empty() && news.faults.empty(), "built-in files and other files are none of these");
    put(dir / "tr.txt", "# language: T\xC3\xBCrk\xC3\xA7" "e\nBack => Geri\n");
    put(dir / "cs.txt", "# language: \xC4\x8C" "e\xC5\xA1tina\nBack => Zp\xC4\x9Bt\n");
    std::string sign = Languages::sign(dir);
    news = all.look(dir);
    const int cs = all.find("cs"), tr = all.find("tr");
    check(news.changed.size() == 2 && cs >= vhlang::kCount && tr > cs && all.choices() == std::vector<int>{0, 1, 2, cs, tr}, "two new ones, in order");
    same(all.name(cs), "\xC4\x8C" "e\xC5\xA1tina");
    check(all.look(dir).changed.empty() && Languages::sign(dir) == sign, "nothing new: nothing is told again");
    put(dir / "polish.txt", "# language: Polski\nBack => Wstecz\n"), put(dir / "pl.txt", "Back => Wstecz\n");
    check(Languages::sign(dir) != sign, "the folder looks different");
    news = all.look(dir);
    check(news.changed.empty() && news.faults.size() == 2, "a wrong file name and a missing name are said");
    check(all.look(dir).faults.empty(), "once");
    put(dir / "cs.txt", "# language: \xC4\x8C" "e\xC5\xA1tina\nBack => Zp\xE9\n");  // broken while it is in use
    news = all.look(dir);
    check(news.changed == std::vector<int>{cs} && news.faults.size() == 1 && !all.there(cs) && all.find("cs") < 0, "a broken file takes its language away");
    put(dir / "cs.txt", "# language: \xC4\x8C" "esky\nBack => Zp\xC4\x9Bt\nHome => Dom\xC5\xAF\n");
    news = all.look(dir);
    check(news.changed == std::vector<int>{cs} && all.there(cs) && all.name(cs) == "\xC4\x8C" "esky", "mended: the same number again");
    fs::remove(dir / "tr.txt");
    check(all.look(dir).changed == std::vector<int>{tr} && !all.there(tr) && all.choices().size() == 4, "gone");
    for (char a = 'a'; a <= 'z'; ++a) put(dir / (std::string("x") + a + ".txt"), std::string("# language: ") + a + "\nBack => B\n");
    news = all.look(dir);
    check(all.count() == vhlang::kMost && !news.faults.empty(), "more than there is room for: said, no crash");
    check(all.code(99) == "en" && all.name(-1) == "English", "a number that does not exist is English");
}

static int g_cuts = 0, g_outside = 0;
static std::vector<std::string> g_texts;
static void chooser() {
    const auto text = [](const char* utf8, float x, float y, float size, uint32_t, int align) {
        const float w = ui::textWidth(utf8, size), left = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
        g_outside += left < 0.004f || left + w > 0.996f || y < 0.f || y + size * 1.33f > 1.f;
        g_texts.push_back(utf8);
    };
    const ui::Canvas canvas{[](float, float, float, float, uint32_t) {}, [](const float*, int, uint32_t) {}, text, [](int, float, float, float, float, float) {}, false, &g_cuts};
    const auto shows = [](const std::string& what) { return std::find(g_texts.begin(), g_texts.end(), what) != g_texts.end(); };
    ui::State s;
    s.page = ui::LANG, s.firstLang = true;
    for (int i = 3; i < 14; ++i) s.tongues.push_back({i, "Language " + std::to_string(i), "X" + std::to_string(i), "Go " + std::to_string(i)});
    const auto press = [&](bool ui::Input::* key) {
        ui::Input in;
        in.*key = true, g_texts.clear();
        return ui::frame(canvas, s, in);
    };
    for (int i = 0; i < 3; ++i) press(&ui::Input::down);
    check(s.sel == 12 && shows("Language 12") && !shows("English") && shows("13 / 14"), "14 languages: the page goes with the choice, " + std::to_string(s.sel));
    press(&ui::Input::up);
    check(s.sel == 8, "one row up");
    check(press(&ui::Input::enter) == ui::LANG_CHANGED && s.lang == 8 && s.page == ui::HOME, "chosen by its number");
    g_texts.clear(), ui::frame(canvas, s, ui::Input{});
    check(shows("X8") && !shows("EN"), "the row of languages at the top shows the ones around the chosen one");
    check(!g_cuts && !g_outside, "nothing cut, nothing outside");
}

static void samples(const fs::path& source, const fs::path& dir) {
    std::error_code ec;
    fs::remove_all(dir, ec), fs::create_directories(dir / "lang");
    for (const char* code : {"pl", "cs", "tr", "uk", "el"}) fs::copy_file(source / "tests" / "lang" / (std::string(code) + ".txt"), dir / "lang" / (std::string(code) + ".txt"), ec);
    fs::copy_file(source / "lang" / "de.txt", dir / "lang" / "de.txt", ec);
    vhlang::load(dir);
    const auto news = vhlang::languages().look(dir / "lang");
    check(news.changed.size() == 5 && news.faults.empty(), "five samples");
    for (const std::string& n : news.notes) check(n.find("left out") == std::string::npos, n);
    const auto use = [&dir](const char* code) {
        const int lang = vhlang::fromCode(code);
        vhlang::install(lang, vhlang::wordsOf(dir, lang)), vhlang::current() = lang;
        return lang;
    };
    use("pl");
    same(vhlang::tr("Settings"), "Ustawienia"), same(vhlang::tr("SETTINGS"), "USTAWIENIA");
    same(vhlang::tr("5 days"), "5 dni"), same(vhlang::tr("22 days"), "22 dni"), same(vhlang::tr("1 day"), "1 dzie\xC5\x84"), same(vhlang::tr("3 days"), "trzy dni");  // an exact number wins
    same(vhlang::tr("Nobody has translated this"), "Nobody has translated this");  // stays English
    use("tr");
    same(vhlang::tr("Language"), "Dil"), same(vhhub::textWidth(vhlang::Shown{"dil"}, 1.f, true) == vhfont::width("D\xC4\xB0L", 1.f) ? "dotted" : "plain", "dotted");
    const int uk = use("uk");
    same(vhlang::tr("SETTINGS"), "\xD0\x9D\xD0\x90\xD0\x9B\xD0\x90\xD0\xA8\xD0\xA2\xD0\xA3\xD0\x92\xD0\x90\xD0\x9D\xD0\x9D\xD0\xAF");
    vhlang::install(uk, {});
    same(vhlang::tr("Settings"), "Settings");  // the table went: English at once, nothing remembered
    vhlang::current() = vhlang::DE;
    same(vhlang::tr("Back"), "Zur\xC3\xBC" "ck");
    vhlang::current() = vhlang::EN;
}

// What the fonts really draw. The line under each text is as long as the menu thinks the text is.
static void sheet(const fs::path& out) {
    struct Line { const char* what; const char* text; };
    static const Line lines[] = {
        {"Polish", "Za\xC5\xBC\xC3\xB3\xC5\x82\xC4\x87 g\xC4\x99\xC5\x9Bl\xC4\x85 ja\xC5\xBA\xC5\x84, Ustawienia, \xC5\x9Awiat\xC5\x82o"},
        {"Czech", "P\xC5\x99\xC3\xADli\xC5\xA1 \xC5\xBElu\xC5\xA5ou\xC4\x8Dk\xC3\xBD k\xC5\xAF\xC5\x88, Nastaven\xC3\xAD, Zp\xC4\x9Bt"},
        {"Turkish", "\xC4\xB0stanbul \xC4\xB1\xC5\x9F\xC4\xB1k, Ayarlar, de\xC4\x9Fi\xC5\x9Ftir, G\xC3\xB6r\xC3\xBCn\xC3\xBCm"},
        {"Romanian", "\xC8\x98i \xC8\x9B\xC4\x83r\xC4\x83, \xC3\xAEnapoi, set\xC4\x83ri"},
        {"Vietnamese", "Ti\xE1\xBA\xBFng Vi\xE1\xBB\x87t, C\xC3\xA0i \xC4\x91\xE1\xBA\xB7t, Quay l\xE1\xBA\xA1i"},
        {"Ukrainian", "\xD0\x9D\xD0\xB0\xD0\xBB\xD0\xB0\xD1\x88\xD1\x82\xD1\x83\xD0\xB2\xD0\xB0\xD0\xBD\xD0\xBD\xD1\x8F, \xD1\x97\xD0\xB6\xD0\xB0\xD0\xBA, \xD2\x91\xD0\xB0\xD0\xBD\xD0\xBE\xD0\xBA"},
        {"Greek", "\xCE\xA1\xCF\x85\xCE\xB8\xCE\xBC\xCE\xAF\xCF\x83\xCE\xB5\xCE\xB9\xCF\x82, \xCE\xA0\xCE\xAF\xCF\x83\xCF\x89, \xCE\x9A\xCF\x8C\xCF\x83\xCE\xBC\xCE\xBF\xCF\x82"},
        {"Georgian", "\xE1\x83\x9E\xE1\x83\x90\xE1\x83\xA0\xE1\x83\x90\xE1\x83\x9B\xE1\x83\x94\xE1\x83\xA2\xE1\x83\xA0\xE1\x83\x94\xE1\x83\x91\xE1\x83\x98"},
        {"Hebrew", "\xD7\x94\xD7\x92\xD7\x93\xD7\xA8\xD7\x95\xD7\xAA 5 \xD7\x99\xD7\x9E\xD7\x99\xD7\x9D (\xD7\x97\xD7\x96\xD7\x95\xD7\xA8)"},
        {"Arabic", "\xD8\xA7\xD9\x84\xD8\xA5\xD8\xB9\xD8\xAF\xD8\xA7\xD8\xAF\xD8\xA7\xD8\xAA 5 \xD8\xA3\xD9\x8A\xD8\xA7\xD9\x85 (\xD8\xB1\xD8\xAC\xD9\x88\xD8\xB9)"},
        {"Chinese", "\xE8\xAE\xBE\xE7\xBD\xAE\xEF\xBC\x8C\xE8\xBF\x94\xE5\x9B\x9E\xEF\xBC\x8C\xE8\xAF\xAD\xE8\xA8\x80"},
        {"Japanese", "\xE8\xA8\xAD\xE5\xAE\x9A\xE3\x80\x81\xE6\x88\xBB\xE3\x82\x8B\xE3\x80\x81\xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0"},
        {"Korean", "\xEC\x84\xA4\xEC\xA0\x95, \xEB\x92\xA4\xEB\xA1\x9C, \xEA\xB2\x8C\xEC\x9E\x84"},
        {"Hindi", "\xE0\xA4\xB8\xE0\xA5\x87\xE0\xA4\x9F\xE0\xA4\xBF\xE0\xA4\x82\xE0\xA4\x97\xE0\xA5\x8D\xE0\xA4\xB8, \xE0\xA4\xB5\xE0\xA4\xBE\xE0\xA4\xAA\xE0\xA4\xB8"},
        {"Thai", "\xE0\xB8\x81\xE0\xB8\xB2\xE0\xB8\xA3\xE0\xB8\x95\xE0\xB8\xB1\xE0\xB9\x89\xE0\xB8\x87\xE0\xB8\x84\xE0\xB9\x88\xE0\xB8\xB2, \xE0\xB8\x81\xE0\xB8\xA5\xE0\xB8\xB1\xE0\xB8\x9A"},
    };
    vtest::Stage stage;
    vtest::Image seen;
    if (!stage.open() || !stage.size(1600, 1000)) return check(false, "the painter opens");
    stage.list.rect(0, 0, 1, 1, 0x14181FFF);
    float y = 0.03f;
    constexpr float px = 0.034f, aspect = 1600.f / 1000.f;
    for (const Line& l : lines) {
        const std::string large = vhletters::capitals(l.text, std::string(l.what) == "Turkish");
        const float w = vhfont::width(l.text, px) / aspect;
        stage.list.text(l.what, 0.03f, y + 0.008f, 0.022f, 0x8FA0B8FF, 0);
        stage.list.text(l.text, 0.14f, y, px, 0xFFFFFFFF, 0);
        stage.list.rect(0.14f, y + 0.046f, w, 0.002f, 0x46D39AFF);
        stage.list.text(large.c_str(), 0.55f, y, px, 0xFFFFFFFF, 0);
        stage.list.rect(0.55f, y + 0.046f, vhfont::width(large, px) / aspect, 0.002f, 0x46D39AFF);
        y += 0.063f;
    }
    fs::create_directories(out);
    check(stage.paint(seen) && vtest::savePng(out / "writings.png", seen), "the sheet of writings");
    // The first page of the launch screen with the samples beside the three built-in ones.
    static vinco::List* list = nullptr;
    list = &stage.list, stage.list.clear();
    const ui::Canvas canvas{[](float x, float y, float w, float h, uint32_t c) { list->rect(x, y, w, h, c); }, [](const float* xy, int n, uint32_t c) { list->shape(xy, n, c); },
                            [](const char* t, float x, float y, float size, uint32_t c, int align) { list->text(t, x, y, size, c, align); }, [](int, float, float, float, float, float) {}, false, nullptr};
    ui::State s;
    s.page = ui::LANG, s.firstLang = true, s.sel = 5, s.t = 9.f;
    for (const int i : vhlang::languages().choices())
        if (i >= vhlang::kCount) s.tongues.push_back({i, vhlang::nameOf(i), vhletters::capitals(vhlang::codeOf(i)), vhlang::languages().go(i)});
    if (stage.size(1920, 1080)) ui::frame(canvas, s, ui::Input{});
    check(stage.paint(seen) && vtest::savePng(out / "launch.png", seen), "the page with the languages");
}

int main(int argc, char** argv) {
    if (argc < 3) return std::printf("langfilestest <source folder> <work folder> [folder for the sheet]\n"), 2;
    const fs::path work = fs::u8path(argv[2]);
    letters();
    oneFile();
    folder(work / "folder");
    chooser();
    samples(fs::u8path(argv[1]), work / "samples");
    if (argc > 3) sheet(fs::u8path(argv[3]));
    std::printf("langfilestest: %s (%d checks, %d failed)\n", g_bad ? "FAIL" : "PASS", g_checks, g_bad);
    return g_bad ? 1 : 0;
}
