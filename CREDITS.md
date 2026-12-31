# Credits: who inspired VINCØ

VINCØ stands on what other people found out and published. They showed the way, and this page thanks them. **None of their code is in VINCØ.** What is included from
others, the libraries, open data, lists and pictures, stands with its makers and licences on another page: [NOTICE.md](NOTICE.md).

All projects here are independent. They have no part in VINCØ and cannot help with it: please bring questions and faults to
[VINCØ's own issues](https://github.com/BattleOnTheRock/VINCO/issues).

## How VINCØ came about

VINCØ began in December 2026 as a menu on [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich. The versions 0.3.4 to 0.10.0 were built on it and also held
adapted parts of other projects; the notices of those versions name them.

**For 1.0.0 every part that came from another project was written anew.** One side read the originals and wrote down what the code has to do and which facts it needs. The
other side built it from these descriptions alone, without the originals, with tests of its own. Before the release the finished source was compared with the originals.

Names, numbers and arguments of the game's functions come from the GTA VI NativeDB ([NOTICE.md](NOTICE.md#gta-vi-nativedb)). A few rows need functions of the game that have no such
entry. They run on build 1.0.2.1 only, and only after the first bytes of each function were compared with that build; on any difference nothing is called.

The code was written with the help of an AI coding assistant (Claude Code), by the plans, decisions and tests of VINCØ's author.

**Name and logo.** The logo was made with an AI picture program. Name and logo stay reserved: they are not covered by the licence ([LICENSE-EXPLAINED.md](LICENSE-EXPLAINED.md#name-and-logo)).

## Inspired by

### Hooks, menus and tools

| Project | By | What VINCØ learned from it |
|---|---|---|
| [ViceHook](https://github.com/0x000NULL/vicehook) | Ethan Aldrich and contributors, among them XandarNull and Woovie | How to reach the game's script machine and call its functions, how to load plugins and draw over the game, a console and a tracer for them, and what a Lua interface for mods can look like. VINCØ keeps the names of that first Lua interface, so that mods written for it go on working. Its list of the story's mission starts and the numbers of ten marker colours are included: [NOTICE.md](NOTICE.md#mission-starts) |
| [Kerosene](https://github.com/ACDevkit/Kerosene) | ACDevkit and the Kerosene contributors, among them realKarasu, Storm, SixEyedVixen, nvianin, Maxello1, akarakalp, Gamen0ut, dschmidt10, D-E-N-U, chendaleiQ, Daniel210191, codeApe-7, Syarx, DeVerino-DVR and Maksim1235678901 | Money as a transaction of the game, body armour, items, weapon parts, clothes and looks, the training values, weather, self-driving along the route, sirens, tyres and stance, six stars, running indoors, the riot, the one shake that moves the view, the taxi look of two cars, and the rules behind the mod *Bounty*. Some of its lists are included: [NOTICE.md](NOTICE.md#kerosenes-lists) |
| [VISE](https://github.com/letilav0/VISE) | letilav0 | Many findings about how the game works inside: spawning people, saves, doors, phone, voices, poses, hint box, explosions, waves and wet roads, damage of vehicles; the ideas behind *Courier jobs*, *Taxi fares*, *Cruise control*, *Speed records* and *Quit game* |
| [Riptide](https://github.com/Dev-gu/Riptide) | Dev-gu | The big punch of *Superhuman*, giving weapons to other people, lightning, how the bones of a person are named; the ideas behind *Sandbox guns* and *Threat arrows* |
| [Cookie Trainer](https://github.com/sn7d/Cookie-Trainer) | sn7d | Commands for people and bodyguards, the riot, the numbers of the game's controls and a good layout for them |
| [MangoMenu](https://github.com/Lorkydey/MangoMenu) | Lorkydey | How models can be read from the player's own copy of the game and shown in 3D |
| [DeepPockets](https://github.com/tv7/DeepPockets) | tv7 and the Deep Pockets contributors | Where the camera should stand for each part of the body when you try on clothes; with vicerpf: how the parts of a model lie in its file |
| [vicerpf](https://github.com/0x000NULL/vicerpf) and [vicerpf-modloader](https://github.com/0x000NULL/vicerpf-modloader) | their author | How a file of the game, a model and a store of textures are built, and that the game takes single files from the disk into its own list |
| [gta6master](https://github.com/oakboat/gta6master) | oakboat | Wallet and bank, who owns a vehicle, story calls |
| [gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) | KillianG | Reading cash, bank and stash; where the map keeps the waypoint |
| [LeonidaX](https://github.com/a0yark/LeonidaX) | a0yark | How a vehicle becomes the player's own; vehicle trackers |
| [VI-FirstPerson](https://github.com/erfet/VI-FirstPerson) and [gta6-fov-wheel](https://github.com/ChuangHoward902/gta6-fov-wheel) | erfet; ChuangHoward902 and the first_person_native contributors | How the field of view of the game's camera can be widened |
| ViceTweaks | DaRealHansForSure | How people flee; how to tell that the phone is out |
| [Vice Living](https://github.com/pictoe/vice-living) | pictoe | How the real doors of the game can be read; ideas for *Home and sleep* |
| [Leonida Map Tracker](https://github.com/dimouch-design/Leonida-Map-Tracker) | LeonidaInteractiveMap contributors, Dimouch-Mod | How the camera of the game's map moves; the idea of asking the game what has been found (*Collector*) |
| [leonida-live-map](https://github.com/hpz937/leonida-live-map) | hpz937 | The names of the symbols on the game's map |
| [phone-kit](https://github.com/dazacode/phone-kit) | dazacode | The measures of the phone's glass |
| gta6-load-where-saved | its author | The idea of *Come back here* |
| [street-names](https://github.com/DarthPotato/street-names) and [gta6-mod-research](https://github.com/DarthPotato/gta6-mod-research) | DarthPotato and the Street Names authors | How the game names a road. The names of the roads are included: [NOTICE.md](NOTICE.md#street-names) |

### Facts from projects under the GPL

None of their code is in VINCØ 1.0.0. What it uses are facts: which function does what, where the game keeps a value, what somebody saw in the game.

| Project | By | What VINCØ learned from it |
|---|---|---|
| [VODKA](https://github.com/skuza-oss/vodka) | skuza and contributors | How a layer loads mods and reads keys and pads, pause and menu states, the state of the weather, how full streets and pavements are |
| ScriptHook VI | modpapi | What a request for a vehicle has to hold and where a task keeps its state. Its database of functions is a part of VINCØ: [NOTICE.md](NOTICE.md) |
| worldsmith, as used in [palmline](https://github.com/Raxu14/palmline) | **worldsmithh and the worldsmith contributors**; Raxu14 | How the game books things into the inventory and how a garage is laid out: the way behind copying a car into a free spot |
| [save-garage](https://github.com/NotHGM/save-garage) | NotHGM | Sizes of money boxes and garage items in saves; which vehicles a boost does not agree with |
| [neon-tide](https://github.com/NeonTideVI/neon-tide) | NeonTideVI | That a normal car can wear the look of a police car |
| [ghst-trainer](https://github.com/ghstace/ghst-trainer) | ghstace | That the ways of travelling to the waypoint and cleaning a vehicle work in the game |
| HelpMe, LPDFR | keiranross; LPDFRMOD | What makes up a siren with its lights, the hose of the fire service, burning vehicles |
| larp and its forks, VIctory and its forks | LarpCity and others | How the game runs on a PC at all, and in which folders the layers look for mods |
| Protagonist Swap Mod | its author | In which order the game puts on a look |

### Research, lists and names

| Source | By | What VINCØ learned from it |
|---|---|---|
| [vi-natives and vi-data](https://github.com/ragetools) | ragetools | What many functions of the game do and which values its own scripts pass to them |
| [gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) | NotHGM, with JoacoRea, OnlyMoisties, openrage, RAGEngineer, Zia-ullah-khan and many others | Names behind the numbers |
| [gta-vi-data-dumps](https://github.com/DurtyFree/gta-vi-data-dumps) | DurtyFree | Flags of people, kinds of damage, how dirt is counted |
| NativeDB of hexm.net | its authors | Checks of names and arguments |
| "GTA VI (Victory)" table on FearLess | its authors | Values to compare with |
| SixStarMods wiki | SixStarMods | Names of weapons and models |
| six.mics.dev and gta6.house | their authors | Classes of models, beside the pictures (below) |
| A guide to the standout vehicles | allthings.how | How the standout vehicles are called |
| Body shapes | KLVS and Z-ROX (Modmee) | How the shape of a body is changed |
| Weather findings | lowbit, VI-Patch, sov87, maxdoorman, the authors of Larp | Why the weather of the game stood still on a PC |
| [OpenLeonidaLoader](https://github.com/bizkut/OpenLeonidaLoader), [chiev-vi](https://github.com/Lechefdev/chiev-vi), [MKTrainerVI](https://github.com/mikakod/MKTrainerVI) | bizkut; Lechefdev; mikakod | Second opinions |
| Script Hook V for GTA V | Alexander Blade | What an interface looks like that makers of mods for this series know |
| SDL 3 | Sam Lantinga and contributors | The numbers of the buttons and sticks of game pads |
| VI-MP | its authors | What belongs to a siren with its lights |
| [Speech lists of GTA V](https://docs.fivem.net/docs/game-references/speeches/) | the authors of docs.fivem.net | Which lines to ask the game for. VINCØ holds no recordings; the game speaks its own lines |

### Ideas

These mods, games and talks gave an idea. Nothing else was taken from them.

| Idea | From |
|---|---|
| Homes with a sign and a key at the door | Homestead; The Savehouse Mod, SH-Mod and Sleep In Car for GTA V |
| Daily costs, debt from bills nobody pays, a credit score | RealLifeDailyExpenses and RealBank for GTA V; banking scripts for FiveM |
| A stop by the police, with papers and a fine | Better Traffic Laws and PullMeOverRemade for GTA V |
| Wounds that need care | GunShot Wound 2 and Dynamic Body Damage System for GTA V |
| Gangs that remember, small businesses | Los Santos RED for GTA V |
| Friends you can call, and somebody at your side who follows, fights and drives | Buddy Control, Partner In Crime and other crew mods for GTA V |
| Work as firefighter, paramedic or bus driver | the service jobs of GTA III to V |
| Disasters you start yourself | the chaos mods of GTA V |
| A dog at your side | Pets V, DogDog and MyDog for GTA V |
| Flashing the lights at the car ahead | Flash to pass by Nosee |
| What a harder, more real game should have | the wish lists of players in 2026, above all the thread on hardcore realism at GTAForums |
| Stress, looks, witnesses | Dark Future for Cyberpunk 2077; Kingdom Come: Deliverance II; GTA VI Realism, Crime and Police Rebalance |
| The widget *Story meters* | HUD Meters |
| Leaving the game from the menu | Vice Patch; VISE |
| Mods made for other loaders: names, signatures and folders, so that their mods can run; no code taken | ViceHook 0.9, 0.16 and 0.18; VISE 0.8 and 0.9; Kerosene 0.13.5 and 0.14.0; Riptide 1.15 and 1.16 |
| People say the line that fits the moment best | a talk by Valve at the Game Developers Conference 2012 |

## Pictures

The pictures in the libraries were made by others:

- **clothes:** viced.gg (WAN Interactive Network) and gtafits.com (Akrew)
- **vehicles, people, animals, props and weapons:** six.mics.dev and gta6.house
- **62 pictures of food, drinks and small things:** our own, drawn by `tools/draw_goods.py`
- **many props, people without a picture until now, single vehicles and animals:** [gta6.gg](https://gta6.gg/models/) with [LeonidaPedia](https://leonidapedia.wiki/)
- **184 of the props:** VicePreviews by afkarxyz

Thank you for letting everybody see what they are about to choose! What holds for these pictures: [NOTICE.md](NOTICE.md#pictures-in-the-libraries).

## Special thanks

- **To cyberleak** – none of this would exist without you. Thank you for opening the door.
- **To every GitHub creator and contributor** – the reverse engineers, native hunters, tool builders, testers and everyone who shared research, dumps, scripts and fixes in the
  open. Every menu row in VINCØ stands on work you published for free.
- **To all the keyboard pirates out there** – everyone who helped, tested, reported bugs and kept digging when things broke.
- **No paywalls, no gatekeepers, no exclusives** – just people sharing what they know.

Is somebody missing, or named in a way they do not like? Please open an [issue](https://github.com/BattleOnTheRock/VINCO/issues).
