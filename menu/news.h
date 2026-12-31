// What is new, and what is planned: the one place for both lists of the window "What's new" on the launch screen (launch_news.h).
// Texts only. Short: a title, one sentence, and two to four more that fold out. At most twelve points; for a new version put the new ones on
// top with its number and take the oldest away. The words come from CHANGELOG.md and ROADMAP.md; above each line of kPlans stands
// its point in ROADMAP.md; it promises no date and says nothing of what is locked there. German and Spanish: lang/. Checked by tests/news_test.py.
#pragma once

namespace vhlaunchui {

struct NewsItem {
    const char* since;  // the version that brought it; nothing in kPlans
    int icon;
    bool testing;       // the changelog says that it is in testing, all of it or a part
    const char *title, *line;
    const char* more[4];
};
inline constexpr NewsItem kNews[] = {
    {"1.1.0", I_SLIDERS, true, "There are several designs", "Look at all of them and choose: for the menu, the displays and the messages.",
     {"In the menu (F4): SETTINGS > Designs.", "In the setup: \"How should it look?\".", "Modern is the new one for the displays: clear cards and large numbers.", "If you had chosen another design for them, it stayed."}},
    {"1.1.0", I_KEYCAP, false, "A new phone", "Fifteen apps with tabs, and a home screen with clock, weather and your part of town.",
     {"Q and E turn the tabs. A red number says that something waits for you.", "You want the small phone back? ME > View > Phone size."}},
    {"1.1.0", I_STAR, true, "Police work on both sides", "Stop cars and chase people on duty, or be the one who is stopped.",
     {"On duty: speed radar, sobriety tests, spike strips and calls that turn out differently each time.", "On the other side: give up at gunpoint, ride to the station and wait in a cell.",
      "You need the mods Police duty and Better Life: switch them on at MODS."}},
    {"1.1.0", I_GEM, true, "A life from the beginning", "Start without a home, a car, a licence or an account, and earn them one by one.",
     {"Choose it in the setup, with \"Depth and role-play\" or \"Creator's Choice\".", "The game's own money, cars and homes stay as they are."}},
    {"1.1.0", I_LIST, true, "Papers with your picture", "An ID card, a driving licence and a passport, and officers who ask for them.",
     {"A button in the phone takes your picture for the ID card. It stays on your computer.", "A fishing licence is new as well. The checks can be switched off."}},
    {"1.1.0", I_FLASK, true, "Injuries and first aid", "It counts where you are hit, and somebody may help you up.",
     {"A leg slows you, a hit hand drops the gun, and a vest helps.", "How hard it is, you choose: Light, Realistic or Hard."}},
    {"1.1.0", I_CUBE, true, "Real places of the game", "Offices, a hospital, a police station and a prison with their own doors and desks.",
     {"Walk in from the street: town hall, lawyer, insurance and job agency.", "You are served at the real counters of about 150 banks, shops and restaurants."}},
    {"1.1.0", I_BOLT, true, "Calmer than before", "Fewer messages at a time, and fewer things that happen to you unasked.",
     {"Two notes at once, dangers first. What came too late is on the phone under \"Past notes\".", "You set how much you want to see: ME > View > Amount of messages."}},
    {"1.1.0", I_STAR, true, "New mods", "Among them City careers, City hack, Outbreak, Hits and falls and Doors.",
     {"Look which of them you want: in the setup, or in the menu at MODS.", "Each one has a guide that tells you how it begins."}},
    {"1.1.0", I_CUBE, true, "A mod manager", "Your mods as a list or as cards, with pictures, profiles and a check.",
     {"It is at MODS > Library. It shows what a mod needs before you switch it.", "Plugins made for other loaders need a file that is a download of its own now."}},
    {"1.1.0", I_LIST, true, "A new inventory and recorder", "Larger windows with pictures, and clips you cut by dragging two marks.",
     {"The inventory sorts by kind, name or quantity, and drops things for you.", "The recorder repairs a film in H.264 that broke off."}},
    {"1.1.0", I_DISK, true, "Safer for your saves", "The setup copies your saves before it changes anything.",
     {"The last start did not end well? Then you are asked whether to start once without mods.", "Handcuffs or a dark screen that stay: ME > Vitals > Put me right.",
      "The logs are in the folder VINCO/logs, inside your mods folder."}},
};
inline constexpr NewsItem kPlans[] = {
    // ROADMAP.md: 1.0.x · Confirm and fix
    {"", I_FLASK, false, "First: confirm what is there", "Every function and every mod is to be played and checked in the game.",
     {"What does not work is mended, or named among the known issues.", "Long sessions, updates and saves are part of it."}},
    // ROADMAP.md: Online protection 0.1
    {"", I_BOLT, false, "Protection for online sessions", "VINC\xC3\x98 is to recognise an online session and lock itself there.",
     {"Back in the story everything works again, without a restart.", "It sends nothing and asks no server."}},
    // ROADMAP.md: Better Life goes deeper
    {"", I_GEM, false, "Better Life goes deeper", "The plan for everyday life and the law goes on, step by step.",
     {"More careers are still open.", "Before that, each part has to be played from beginning to end."}},
    // ROADMAP.md: The phone
    {"", I_KEYCAP, false, "Our phone and the game's", "A call of the story is to come first, every time.",
     {"The change between the two phones has to be confirmed in the game.", "Until then our apps close when a call comes."}},
    // ROADMAP.md: For people who write mods
    {"", I_CUBE, false, "More for people who write mods", "Mods are to offer places and jobs to each other.",
     {"A mod written for one version is to run on the next one, too.", "A test is to check that."}},
    // ROADMAP.md: More languages
    {"", I_LIST, false, "More languages", "A language from a text file works already. Somebody has to write one.",
     {"docs/TRANSLATING.md says how.", "You need no tools for it, only an editor."}},
    // ROADMAP.md: Rear-view mirror and reversing camera
    {"", I_SLIDERS, false, "A reversing camera", "As a small picture. So far that picture stays empty.",
     {"What there is today turns the whole view.", "The mirror works already. It needs ray tracing."}},
    // ROADMAP.md: Talking to story people in free roam
    {"", I_STAR, false, "Talking to people of the story", "Later, outside of missions.",
     {"Until then the game's own options are the only ones with them.", "So the missions start and run as they should."}},
};

}  // namespace vhlaunchui
