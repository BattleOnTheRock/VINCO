// Where our files are (menu/folders.h): the four folders out of the hook's table, the search for a file of the layer, the
// key file, and all of it with folders of more than 260 characters, which Windows does not open in the usual form.
//   folderstest <source folder>
#include "../menu/file_core.h"
#include "../menu/folders.h"
#include "../menu/release_shot.h"
#include "support/check.h"
#include "support/temp_folder.h"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace fs = std::filesystem;

namespace {

std::string shown(const fs::path& p) { return p.empty() ? "(empty)" : p.u8string(); }
bool same(const char* what, const fs::path& got, const fs::path& want) { return check(what, got == want, shown(got) + " instead of " + shown(want)); }

// A hook that knows its two folders and nothing else.
struct Table {
    std::wstring folder, logs;
    VincoHook hook{};
    // as hook/log.cpp answers: the bytes needed with the closing 0, written only when there is room for all of them
    static uint32_t logPath(const char* name, char* out, uint32_t size) {
        if (!*name) return 0;
        const std::string text = (fs::path(vinco::hook->logFolder) / (std::string(name) + "_2026-12-23_10-00-00.log")).u8string();
        if (out && size > text.size()) std::memcpy(out, text.c_str(), text.size() + 1);
        return static_cast<uint32_t>(text.size() + 1);
    }
    explicit Table(const fs::path& mods) : folder((mods / L"VINCO").wstring()), logs((mods / L"VINCO" / L"logs").wstring()) {
        hook.size = sizeof(hook), hook.version = VINCO_VERSION, hook.folder = folder.c_str(), hook.logFolder = logs.c_str(), hook.logPath = &logPath;
        vinco::hook = &hook;
    }
    ~Table() { vinco::hook = nullptr; }
};

// A temporary folder for paths that Windows does not reach in the usual form: they have to go in the other one.
struct LongTempFolder : vtest::TempFolder {
    using TempFolder::TempFolder;
    ~LongTempFolder() {
        std::error_code ec;
        fs::remove_all(L"\\\\?\\" + path().wstring(), ec);
    }
};

bool write(const fs::path& file, const char* text) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary);
    out << text;
    out.close();
    return static_cast<bool>(out);
}
std::string read(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void withoutHook() {
    same("no hook yet: no data folder", dataFolder(), {});
    same("no hook yet: no folder for logs", logsFolder(), {});
    same("no hook yet: no folder for scripts", scriptsFolder(), {});
    same("no hook yet: no layer", layerFolder(), {});
    Table t(L"C:\\Game\\mods");
    t.hook.logFolder = nullptr;
    same("a table without the folder for logs", logsFolder(), {});
    t.hook.size = 8;
    same("a table that ends before the folder", dataFolder(), {});
}

void fourFolders() {
    Table t(L"C:\\Game\\mods");
    same("data", dataFolder(), L"C:\\Game\\mods\\VINCO");
    same("logs", logsFolder(), L"C:\\Game\\mods\\VINCO\\logs");
    same("scripts lie beside our folder, not in it", scriptsFolder(), L"C:\\Game\\mods\\scripts");
    same("the layer lies above mods", layerFolder(), L"C:\\Game");
    same("a file nobody has: where the layer would have it", layerFile(L"no-such-file.ini"), L"C:\\Game\\no-such-file.ini");
    const std::wstring special = L"D:\\Spiele \x00FC\\L\x00E1yer \x65E5\\mods";
    Table u(special);
    same("a folder with other letters", scriptsFolder(), fs::path(special) / L"scripts");
}

void layerFiles() {
    const vtest::TempFolder temp("folderstest");
    const fs::path layer = temp.path() / L"layer", program = vhfolders::programFolder();
    Table t(layer / L"mods");
    wchar_t own[32768] = {};
    GetModuleFileNameW(nullptr, own, 32767);
    same("the folder of the running program", program, fs::path(own).parent_path());
    const fs::path name = fs::path(own).filename();
    same("only the program's folder has it", layerFile(name), program / name);
    check("a file for the layer", write(layer / name, "x"));
    same("both have it: the layer's own counts", layerFile(name), layer / name);
    fs::create_directories(layer / L"data");
    same("a folder is found as well", layerFile(L"data"), layer / L"data");
    same("an empty folder in the list is skipped", vhfolders::firstWith({{}, layer}, name), layer / name);
    same("no folder at all", vhfolders::firstWith({{}, {}}, name), {});
}

// The log files of the menu's own recorders stand beside the hook's, with the time of the start in the name.
void runLogs() {
    using vhfolders::runLog;
    same("no hook yet: no log file", runLog("VINCO_Signals"), {});
    Table t(L"C:\\Game \x65E5\\mods");
    same("a log file of this run", runLog("VINCO_Signals"), L"C:\\Game \x65E5\\mods\\VINCO\\logs\\VINCO_Signals_2026-12-23_10-00-00.log");
    same("no name: no log file", runLog(""), {});
    t.hook.logPath = nullptr;
    same("a hook that has no log files", runLog("VINCO_Signals"), {});
}

void keyFile() {
    const vtest::TempFolder temp("folderstest-keys");
    Table t(temp.path() / L"mods");
    SetEnvironmentVariableW(L"LARP_MNK_BINDINGS", nullptr);
    LayerKeys k = layerKeys();
    same("keys: the layer's own file", k.file, temp.path() / L"controls.ini");
    check("keys: nobody named it", !k.named);
    SetEnvironmentVariableW(L"LARP_MNK_BINDINGS", L"C:\\Somewhere\\bindings.ini");
    k = layerKeys();
    same("keys: the file the layer names", k.file, L"C:\\Somewhere\\bindings.ini");
    check("keys: and that it was named", k.named);
    const std::wstring deep = L"C:\\" + std::wstring(200, L'a') + L"\\" + std::wstring(200, L'b') + L"\\" + std::wstring(200, L'c') + L"\\bindings.ini";
    SetEnvironmentVariableW(L"LARP_MNK_BINDINGS", deep.c_str());
    same("keys: a named file with 616 characters", layerKeys().file, L"\\\\?\\" + deep);
    SetEnvironmentVariableW(L"LARP_MNK_BINDINGS", L"");
    check("keys: an empty name is none", !layerKeys().named);
    SetEnvironmentVariableW(L"LARP_MNK_BINDINGS", nullptr);
}

void longFolders() {
    using vhfolders::reachable;
    const fs::path shortOne = L"C:\\Game\\mods\\VINCO";
    same("a short path stays as it is", reachable(shortOne), shortOne);
    same("no path stays none", reachable({}), {});
    const std::wstring many(300, L'x');
    // up to where a folder stays as it is: the longest name below it just fits into 259 characters
    const auto folderOf = [](std::size_t length) { return fs::path(L"C:\\" + std::wstring(length - 3, L'q')); };
    same("the longest folder that stays as it is", reachable(folderOf(160)), folderOf(160));
    same("one character more", reachable(folderOf(161)), fs::path(L"\\\\?\\" + folderOf(161).wstring()));
    same("a folder with longer names below it stays so for less long", reachable(folderOf(113), 146), folderOf(113));
    same("and one character more", reachable(folderOf(114), 146), fs::path(L"\\\\?\\" + folderOf(114).wstring()));
    same("a long one is written for Windows", reachable(L"C:\\" + many), L"\\\\?\\C:\\" + many);
    same("not twice", reachable(L"\\\\?\\C:\\" + many), L"\\\\?\\C:\\" + many);
    same("a long one on another computer", reachable(L"\\\\pc\\share\\" + many), L"\\\\?\\UNC\\pc\\share\\" + many);
    same("with slashes of the other kind", reachable(L"C:/Game/" + many), L"\\\\?\\C:\\Game\\" + many);
    same("a relative one cannot be written so", reachable(many), many);
    // Windows cleans up a path of the usual form by itself, but not one of this form
    same("with a separator twice", reachable(L"C:\\Game\\\\" + many), L"\\\\?\\C:\\Game\\" + many);
    same("with steps back", reachable(L"C:\\Game\\.\\old\\..\\" + many), L"\\\\?\\C:\\Game\\" + many);

    using vhfolders::inside;
    same("a name with a folder in it", inside(shortOne, "thumbs/clothing_1.png"), L"C:\\Game\\mods\\VINCO\\thumbs\\clothing_1.png");
    same("a name with a folder in it, in a long folder", inside(L"\\\\?\\C:\\" + many, "thumbs/clothing_1.png"), L"\\\\?\\C:\\" + many + L"\\thumbs\\clothing_1.png");

    using vhfolders::plain;
    same("and back, as people write it", plain(L"\\\\?\\C:\\" + many), L"C:\\" + many);
    same("and back, on another computer", plain(L"\\\\?\\UNC\\pc\\share"), L"\\\\pc\\share");
    same("a usual path has nothing to take off", plain(shortOne), shortOne);

    const LongTempFolder temp("folderstest-long");
    fs::path layer = temp.path();
    for (int i = 0; i < 6; ++i) layer /= L"a folder with a name of fifty characters, number " + std::to_wstring(i);
    Table t(layer / L"mods");
    check("the folder has more than 260 characters", t.folder.size() > 300, std::to_string(t.folder.size()));
    const fs::path settings = dataFolder() / L"VINCO_Settings.ini";
    check("a file in the long folder can be written", write(settings, "speed=2\n"));
    check("and read", read(dataFolder() / L"VINCO_Settings.ini") == "speed=2\n");
    std::error_code ec;
    check("and is seen", fs::exists(settings, ec));
    check("a mod in the long folder", write(scriptsFolder() / L"alpha" / L"main.lua", "-- x\n") && fs::exists(scriptsFolder() / L"alpha" / L"main.lua", ec));
    check("the long folder for logs", write(logsFolder() / L"one.log", "line\n") && read(logsFolder() / L"one.log") == "line\n");
    check("a file of the layer in the long folder", write(layerFolder() / L"controls.ini", "Map = M\n") && read(layerFile(L"controls.ini")) == "Map = M\n");
    // the picture library names its pages with '/' (menu/thumb_atlas.h)
    check("a page of pictures in the long folder", write(dataFolder() / L"thumbs" / L"clothing_1.png", "x") && read(vhfolders::inside(dataFolder(), "thumbs/clothing_1.png")) == "x");
    check("a log file of the menu in the long folder", write(vhfolders::runLog("VINCO_Discovery"), "line\n") && read(logsFolder() / L"VINCO_Discovery_2026-12-23_10-00-00.log") == "line\n",
          shown(vhfolders::runLog("VINCO_Discovery")));
}

// Between the length at which a folder comes in the other form (160) and the one Windows allows (259) nothing may get lost: up to
// there the plain path would have done.
void betweenShortAndLong() {
    const LongTempFolder temp("folderstest-between");
    for (const std::size_t want : {150, 161, 200, 240}) {
        fs::path mods = temp.path();
        const std::size_t have = mods.native().size() + 1 + 11;  // "\\mods\\VINCO"
        if (want > have) mods /= std::wstring(want - have, L'm');
        Table t(mods / L"mods");
        const std::string length = std::to_string(t.folder.size()) + " characters";
        check("a folder between short and long", t.folder.size() == want || want < have, length);
        bool all = true;
        for (const char* name : {"thumbs/clothing_1.png", "lang/de.txt", "VINCO_Settings.ini"})
            all = write(vhfolders::inside(dataFolder(), name), name) && read(vhfolders::inside(dataFolder(), name)) == name && all;
        check("its files are found", all, length);
        check("and by the plain path as well, as long as Windows takes it", t.folder.size() > 235 || read(fs::path(t.folder) / "thumbs/clothing_1.png") == "thumbs/clothing_1.png", length);
    }
}

// No length of the folder may be the one at which the longest of our names is lost: neither a file of a release or a setting while it is
// written (a second one, ".part", stands beside it then) nor a picture of the Release test, written as the Release test writes it.
void roomForOurFiles(const fs::path& source) {
    std::string longest;  // below mods\VINCO or mods\scripts, as the package lays it out (CMakeLists.txt)
    const auto look = [&](const fs::path& from, const char* to) {
        std::error_code ec;
        for (fs::recursive_directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = to + it->path().lexically_relative(from).u8string();
            if (it->is_regular_file(ec) && name.size() > longest.size()) longest = name;
        }
    };
    look(source / "mods-builtin" / "scripts", "");
    look(source / "lang", "lang/"), look(source / "mapnames", "mapnames/"), look(source / "thumbs", "thumbs/");
    check("the names of a release fit into the room for them", !longest.empty() && 1 + longest.size() + 5 <= vhfolders::kRoom - 2, longest);  // 2: "scripts" is longer than "VINCO"

    {   // a picture of a screen in HDR: what is brighter than white keeps its shape and its colour
        const auto shown = [](float r, float g, float b) { std::array<BYTE, 3> o{}; const float in[] = {r, g, b}; vhshot::toneMap(in, o.data()); return o; };
        const auto black = shown(0, 0, 0), grey = shown(.4f, .4f, .4f), white = shown(1.75f, 1.75f, 1.75f), sky = shown(6, 6, 6), sun = shown(125, 125, 125), red = shown(12, 3, 3), below = shown(-.2f, .4f, .4f);
        check("the light of a screen in HDR, from black to the sun", black[0] == 0 && black[0] < grey[0] && grey[0] < white[0] && white[0] < sky[0] && sky[0] < sun[0] && red[0] > red[1] + 60 && below[0] == 0,
              std::to_string(grey[0]) + " " + std::to_string(white[0]) + " " + std::to_string(sky[0]) + " " + std::to_string(sun[0]));
        check("numbers of half the size", vhshot::halfToFloat(0x3C00) == 1.0f && vhshot::halfToFloat(0xC000) == -2.0f && vhshot::halfToFloat(0x3555) > .333f && vhshot::halfToFloat(0x3555) < .334f && vhshot::halfToFloat(0x7C00) > 60000.0f);
    }
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const LongTempFolder temp("folderstest-room");
    vhshot::Picture picture = vhshot::sized(RECT{0, 0, 32, 16}, 32);
    const std::wstring name = std::wstring(vhfolders::kPicture - 4, L'p') + L".jpg", last(vhfolders::kRoom - 5 - 1, L's');
    const std::size_t have = temp.path().native().size() + 1 + 11;  // "\mods\VINCO"
    for (std::size_t want = std::max<std::size_t>(have + 1, 90); want <= 170; ++want) {
        const fs::path mods = temp.path() / std::wstring(want - have, L'm') / L"mods";
        Table t(mods);
        const std::string length = std::to_string(t.folder.size()) + " characters";
        std::error_code ec;
        const fs::path run = logsFolder() / L"release-test-2026-12-23_100000";
        fs::create_directories(run, ec);
        if (t.folder.size() != want || !vhshot::writeJpeg(picture, run / name) || !fs::is_regular_file(run / name, ec) || !fs::file_size(run / name, ec)) {
            check("a picture of the Release test with the longest name", false, length + " of the folder, " + std::to_string((run / name).native().size()) + " of the picture");
            break;
        }
        if (!filecore::writeWhole(dataFolder() / last, "speed=2\n") || read(dataFolder() / last) != "speed=2\n") {
            check("a file with the longest name there is room for", false, length);
            break;
        }
        if (want == 170) check("the longest names in folders of every length up to 170 characters", true);
    }
    if (SUCCEEDED(co)) CoUninitialize();
}

// A folder with letters that no code page of Windows has all of. Whoever makes narrow text of it gets an exception.
void otherLetters() {
    const vtest::TempFolder temp("folderstest-letters");
    Table t(temp.path() / L"\x0418\x0433\x0440\x044B \x0142\x0105 \x65E5\x672C" / L"mods");
    check("a file of ours beside letters of many languages", write(dataFolder() / L"VINCO_Settings.ini", "speed=2\n") && read(dataFolder() / L"VINCO_Settings.ini") == "speed=2\n");
    check("a file of the layer there", write(layerFolder() / L"controls.ini", "Map = M\n") && read(layerFile(L"controls.ini")) == "Map = M\n");
    check("a log file there", write(vhfolders::runLog("VINCO_Signals"), "line\n") && read(logsFolder() / L"VINCO_Signals_2026-12-23_10-00-00.log") == "line\n");
}

// What the Explorer is handed to show a folder. Without the '\\' at its end Windows runs a program of that name that lies beside the folder
// ("logs.cmd" beside "logs"): an archive unpacked into the mods folder can bring one.
void foldersToShow(const fs::path& source) {
    const vtest::TempFolder temp("folderstest-show");
    Table t(temp.path() / L"mods");
    fs::create_directories(logsFolder());
    check("a file beside the folder with its name", write(dataFolder() / L"logs.cmd", "@echo off\n") && write(dataFolder() / L"logs.exe", "MZ"));
    const std::wstring shown = vhfolders::folderToShow(logsFolder());
    std::error_code ec;
    check("show: the folder itself, with the '\\' behind which Windows looks for no program", shown.size() > 6 && shown.compare(shown.size() - 6, 6, L"\\logs\\") == 0 && fs::is_directory(shown, ec));
    check("show: a program is never handed over", vhfolders::folderToShow(dataFolder() / L"logs.cmd").empty() && vhfolders::folderToShow(dataFolder() / L"logs.exe").empty());
    check("show: nor what is not there, nor nothing", vhfolders::folderToShow(dataFolder() / L"reports-to-send").empty() && vhfolders::folderToShow({}).empty() && !vhfolders::showFolder(dataFolder() / L"reports-to-send") && !vhfolders::showFolder(dataFolder() / L"logs.cmd"));
    check("show: '/' becomes '\\', one at the end stays one", vhfolders::folderToShow(fs::path(dataFolder().wstring() + L"/logs/")) == shown && vhfolders::folderToShow(fs::path(shown)) == shown);
    const LongTempFolder deep("folderstest-show-long");
    const fs::path deepLogs = vhfolders::reachable(deep.path() / std::wstring(120, L'a') / std::wstring(120, L'b') / L"logs", 0);
    fs::create_directories(deepLogs, ec);
    const std::wstring farShown = vhfolders::folderToShow(deepLogs);
    check("show: a folder Windows reaches only in the long form is handed over as people write it", !ec && farShown.compare(0, 4, L"\\\\?\\") != 0 && farShown.size() > 250 && farShown.back() == L'\\', shown == farShown ? "" : fs::path(farShown).u8string().substr(0, 60));
    // Nothing in the menu hands anything else to the shell: no file, no address, no word of a mod.
    int calls = 0, places = 0;
    for (const auto& e : fs::recursive_directory_iterator(source / "menu"))
        if (e.is_regular_file()) {
            const std::string text = read(e.path());
            for (size_t at = 0; (at = text.find("ShellExecute", at)) != std::string::npos; ++at) ++calls;
            for (size_t at = 0; (at = text.find("vhfolders::showFolder(", at)) != std::string::npos; ++at) ++places;
        }
    check("show: the menu hands the shell something in one place only, folders.h", calls == 1 && places >= 5 && read(source / "menu" / "folders.h").find("ShellExecuteW(nullptr, L\"explore\", text.c_str()") != std::string::npos, std::to_string(calls) + " calls, " + std::to_string(places) + " places");
    for (const char* other : {"hook", "sdk"})
        for (const auto& e : fs::recursive_directory_iterator(source / other))
            if (e.is_regular_file()) check("show: the hook hands the shell nothing", read(e.path()).find("ShellExecute") == std::string::npos, e.path().filename().u8string());
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) return std::puts("usage: folderstest <source folder>"), 2;
    withoutHook();
    fourFolders();
    layerFiles();
    runLogs();
    keyFile();
    longFolders();
    betweenShortAndLong();
    roomForOurFiles(argv[1]);
    otherLetters();
    foldersToShow(argv[1]);
    return vtest::finish("folderstest");
}
