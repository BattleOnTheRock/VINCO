// Release test, part "builder" (2026-12-26): SETTINGS > System > Save builder, only looked at. Each template of ours is chosen, the page reads how
// things stand, and it is counted how many of its parts could be read. Nothing is applied: the row that does it is not pressed, and the page
// refuses it while the test runs. Money and training are compared before and after. At the end two things the builder cannot do yet, read only:
// does the game's own list of finds answer to the words its goods are sorted by, and do the game's statistics have the six values of the
// training, the only ones whose names we know. Never the calls that count a find or set a statistic. Included by release_test.inc last.
namespace vhrt {
struct BuilderTest {
    bool on = false;
    vhbuild::Plan plan{};  // what the player had chosen
    int pick = 0, read = 0, parts = 0, lists = 0, asked = 0, found = 0, stats = 0;
    int64_t wallet = -1, account = -1;
    std::string training, open;
} g_builderTest;
std::string builderTraining() {  // the six levels, "": not all of them can be read now
    std::string text;
    for (int person = 0; person < vinco::training::kPersons; ++person) {
        vinco::training::Record r;
        if (!vinco::training::read(person, r)) return {};
        for (int skill = 0; skill < vinco::training::kSkills; ++skill) text += std::to_string(vinco::training::valueOf(r, skill).level) + " ";
    }
    return text;
}
void builderEnd() {  // however the run ends
    if (!g_builderTest.on) return;
    g_builderTest.on = false;
    vhbuilder::g_plan = g_builderTest.plan, vhbuilder::g_pick = g_builderTest.pick;
    vhbuilder::rebuildPage();
}
// Categories: the classes and types the game sorts such goods by. They are its own words, but whether its list of finds uses them is the question.
void builderFinds() {
    BuilderTest& b = g_builderTest;
    const auto goods = vinco::goods::list();
    if (!goods) return line("builder: the game's list of goods is not there");
    std::set<std::pair<uint32_t, uint32_t>> pairs{{0, 0}, {vinco::goods::tag::card, 0}};
    namespace cls = vinco::goods::cls;
    for (const vinco::goods::Good& g : goods->all())
        if (g.cls == cls::collectible || g.cls == cls::document || g.cls == cls::valuable || g.cls == cls::discoverable) pairs.insert({g.cls, 0}), pairs.insert({g.type, 0}), pairs.insert({g.cls, g.type});
    for (const auto& [category, sub] : pairs) {
        if (++b.asked > 60) break;
        const int all = COLLECTABLE::_COLLECTABLE_CATEGORY_GET_NUM_COLLECTABLES(category, sub);
        if (vinco::lastCall != VINCO_CALL_DONE) return line("builder: the list of finds did not answer, no more is asked");
        const int found = COLLECTABLE::_COLLECTABLE_CATEGORY_GET_NUM_FOUND(category, sub);
        if (all <= 0 && found <= 0) continue;
        ++b.lists, b.found += std::max(found, 0);
        line(fmt("builder: finds: category %08X, %08X: %d of %d found", category, sub, found, all));
    }
}
void addBuilder() {
    if (rehearsal()) return once("builder", [] { result(SKIP, "Save builder", "only in the game"); });
    quietPlace();
    once("builder: begin", [] {
        BuilderTest& b = g_builderTest = {};
        b.on = true, b.plan = vhbuilder::g_plan, b.pick = vhbuilder::g_pick;
        b.wallet = vinco::ledger::cash(), b.account = vinco::ledger::account(), b.training = builderTraining();
        setMenuOpen(true), selectMenuPage(BUILDER_P);
    });
    wait(1500);
    for (int i = 0; i < static_cast<int>(vhbuild::ours().size()); ++i) {
        once(fmt("builder: template %d", i + 1), [i] {
            vhbuilder::g_pick = i + 1, vhbuilder::g_looks = 0;
            vhbuilder::chosenTemplate(i + 1);
        });
        // the training and the list of clothes take a moment
        add(fmt("builder: template %d is read", i + 1), 30000, [](ULONGLONG t) { return t > 1500 && (!vhbuilder::g_looksFor || t > 25000); });
        once(fmt("builder: what it says %d", i + 1), [i] {
            BuilderTest& b = g_builderTest;
            for (int part = 0; part < vhbuild::kParts; ++part) {
                const int value = vhbuilder::g_plan[static_cast<size_t>(part)];
                if (!value) continue;
                const vhbuilder::Seen s = vhbuilder::look(part, value);
                const bool known = !s.whole.empty() || s.same || (s.now != vhbuilder::kNotRead && s.now != "being looked for");
                ++b.parts, b.read += known;
                if (!known && b.open.find(vhbuild::info(part).key) == std::string::npos) b.open += (b.open.empty() ? "" : ", ") + std::string(vhbuild::info(part).key);
                line(fmt("builder: template %d: %s: now %s, then %s%s", i + 1, vhbuild::info(part).key, (s.whole.empty() ? s.now : s.whole).c_str(), s.then.c_str(), s.same ? " (so already)" : ""));
            }
        });
        if (i == 1 || i == 3) shot(fmt("save-builder-%d", i + 1));
    }
    once("builder: finds and statistics", [] {
        setMenuOpen(false);
        builderFinds();
        for (int person = 0; person < vinco::training::kPersons; ++person)
            for (int skill = 0; skill < vinco::training::kSkills; ++skill) {
                const int value = vinco::training::statistic(person, skill);
                g_builderTest.stats += value >= 0;
                line(fmt("builder: statistic of person %d, skill %d: %d", person, skill, value));
            }
    });
    wait(1000);
    once("builder: end", [] {
        const BuilderTest b = g_builderTest;
        const std::string training = builderTraining();
        const auto as = [](int64_t was, int64_t is) { return was < 0 || is < 0 || was == is; };  // what cannot be read says nothing
        const bool kept = as(b.wallet, vinco::ledger::cash()) && as(b.account, vinco::ledger::account()) && (b.training.empty() || training.empty() || b.training == training) && !vhbuilder::g_run.ran();
        const bool good = kept && b.parts && b.read == b.parts;
        result(!kept ? FAIL : good ? PASS : LOOK, "Save builder", fmt("%d of %d parts could be read%s%s; money and training %s", b.read, b.parts, b.open.empty() ? "" : ", not: ", b.open.c_str(), kept ? "as before" : "CHANGED"));
        result(LOOK, "Save builder: what it cannot do yet", fmt("%d of %d categories of finds answered, %d finds in them; %d of 6 statistics of the training answered", b.lists, b.asked, b.found, b.stats));
        line(fmt("measure: M%d %s %d of %d parts read, nothing changed: %s; finds: %d of %d categories answered, %d found; statistics: %d of 6", g_round.now ? g_round.now : 420, !kept ? "no" : good ? "yes" : "open",
                 b.read, b.parts, kept ? "yes" : "no", b.lists, b.asked, b.found, b.stats));
        g_menuHow = good || !kept ? "answered" : "unclear";
        builderEnd();
    });
}
}  // namespace vhrt
