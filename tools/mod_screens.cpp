// Pictures of the screens of a mod (vh.screen) without the game, as far as a small script takes them: the mod runs in the pretend world of
// tests/modtest.cpp with the real screens of the menu, the script is written like a test.lua (docs/mod-tests.md), and each T.shot("name") in
// it becomes a file of records (preview_records.h) for tools/launch_preview.py.
//   mod_screens <mods-builtin/scripts> <work folder> <mod or part> <script.lua> <folder for the files> [lang 0|1|2 <source folder>] [mode look skin]
// T.shot("deal@0,400,900") makes three: so many ms after that moment, while the mod itself stands still. So every moment of a movement can
// be looked at.
#define ONLY_THE_WORLD
#include "../tests/modtest.cpp"

#include "../menu/screens_small.h"
#include "../menu/theme.h"
#include "preview_records.h"

using namespace vhscreen;
namespace {
struct Shown : World {
    Screens screens;
    Signs signs() { Signs s; s.now = now; return s; }
    void log(const std::string& t) override { std::fprintf(stderr, "%s\n", t.c_str()); }
    bool screenAdd(Def d) override { return screens.add(std::move(d)); }
    void screenRemove(const std::string& key) override { screens.remove(key); }
    bool screenOpen(const std::string& key, const std::string& path, bool, std::string* why) override { return screens.open(key, path, signs(), why, true); }
    void screenClose(const std::string& key) override { screens.close(key); }
    void screenEnd(const std::string& key) override { screens.drop(key); }
    void screenRefresh(const std::string& key) override { screens.refresh(key); }
};
int draw(Screens& s, const fs::path& to) {
    if (_wfopen_s(&preview::g_file, to.c_str(), L"wb") || !preview::g_file) return -1;
    static int cuts;
    cuts = 0;
    const Canvas window{preview::rect, preview::shape, preview::text, nullptr, false, &cuts, preview::blend};
    preview::rect(0, 0, 1, 1, 0x3C4A55FF);
    const vhlaunchui::Fitting fit(window, fitOf(16.f / 9.f, s.current() ? s.current()->look : SHELF, s.window(), s.size()));
    paintScreen(fit.fitted, s, vhtheme::mode() == vhtheme::DARK, vhtheme::colour, 0.3f, [](const std::string& what, float x, float y, float w, float h) {  // as solid as the menu comes; a stand-in for each picture
        const preview::StandIn mark;
        const uint32_t way = static_cast<uint32_t>(what.empty() ? 0 : what.back()) % 7u * 0x0A0C0400u;
        const float p[8] = {vhlaunchui::fitX(x), vhlaunchui::fitY(y), vhlaunchui::fitX(x + w), vhlaunchui::fitY(y), vhlaunchui::fitX(x + w), vhlaunchui::fitY(y + h), vhlaunchui::fitX(x), vhlaunchui::fitY(y + h)};
        preview::blend(p, 4, 0x5F86A8FFu + way, 0x2B3A45FFu, p[0], p[1], p[4], p[5]);
        return true;
    });
    std::fclose(preview::g_file), preview::g_file = nullptr;
    return cuts;
}
}  // namespace
int main(int argc, char** argv) {
    if (argc < 6) return std::fprintf(stderr, "mod_screens <mods> <work folder> <mod or part> <script.lua> <out folder> [lang source] [mode look skin]\n"), 2;
    const fs::path from = fs::absolute(argv[1]), base = fs::absolute(argv[2]), work = base / "scripts", out = fs::absolute(argv[5]);
    const std::string who = argv[3];
    if (argc > 7) vhlang::load(argv[7]), vhlang::current() = std::atoi(argv[6]);
    vhtheme::mode() = argc > 8 ? std::atoi(argv[8]) : 0, vhtheme::look() = argc > 9 ? std::atoi(argv[9]) : 0, vhtheme::skin() = argc > 10 ? std::atoi(argv[10]) : 1;
    vinco::sample::Game sample;
    sample.use();
    for (uint64_t ms = 0; ms < 60000 && !vinco::goods::list(); ms += 100) vinco::goods::tick(ms);
    if (const char* wrong = takeWork(from, base, false)) return std::fprintf(stderr, "the work folder %s\n", wrong), 2;
    std::error_code ec;
    fs::create_directories(out, ec);
    const bool part = !fs::exists(from / who);
    const std::string folder = part ? "better-life" : who;
    fs::copy(from / folder, work / folder, fs::copy_options::recursive, ec);
    if (ec) return std::fprintf(stderr, "%s could not be copied\n", folder.c_str()), 2;
    std::string on;
    if (part) for (const auto& p : fs::directory_iterator(work / folder / "parts")) {
        const std::string id = p.path().filename().u8string();
        on += (on.empty() ? "\"on." : ",\"on.") + id + "\":" + (id == who ? "true" : "false");
    }
    write(work / folder / "store.json", "{" + on + "}");
    Shown w;
    lh::Host host(w);
    host.setChoices({{folder, true}});
    host.loadAll(work.wstring());
    if (host.mods().empty() || !host.mods()[0]->on) return std::fprintf(stderr, "%s does not start\n", who.c_str()), 1;
    const auto tick = [&](int ms, bool mod) { w.now += static_cast<uint64_t>(ms), w.minutes += ms / 2000.0; if (mod) host.frame(false); w.screens.tick(static_cast<float>(ms) / 1000.f, w.signs(), {}); };
    for (int i = 0; i < 60; ++i) tick(25, true);
    std::string why;
    if (!host.testStart(0, part ? "=" + who : "@" + folder + "/main.lua", who, whole(argv[4]), part ? who : "", &why)) return std::fprintf(stderr, "%s\n", why.c_str()), 1;
    int made = 0;
    for (int guard = 0; host.tap.busy && host.mods()[0]->on && guard < 100000; ++guard) {
        tick(20, true);
        if (const std::string shot = host.tap.shot; !shot.empty()) {
            const size_t at = shot.find('@');
            const std::string name = shot.substr(0, at);
            std::vector<int> times;
            for (size_t i = at; i != std::string::npos && i + 1 < shot.size(); i = shot.find(',', i + 1)) times.push_back(std::atoi(shot.c_str() + i + 1));
            if (times.empty()) times.push_back(400);
            int gone = 0;
            for (const int ms : times) {
                for (; gone < ms; gone += 20) tick(20, false);
                const std::string file = name + (at == std::string::npos ? "" : "-" + std::to_string(ms)) + ".jsonl";
                std::printf("%s: %d shortened\n", file.c_str(), draw(w.screens, out / fs::u8path(file))), ++made;
            }
            host.tap.shot.clear();
        }
        for (const auto& s : host.tap.said) if (s.verdict) std::printf("%s %s\n", s.name.c_str(), s.detail.c_str());
        host.tap.said.clear(), host.tap.log.clear();
    }
    if (!host.tap.error.empty() || !host.mods()[0]->on) std::printf("wrong: %s %s\n", host.tap.error.c_str(), host.mods()[0]->error.c_str());
    return made ? 0 : 1;
}
