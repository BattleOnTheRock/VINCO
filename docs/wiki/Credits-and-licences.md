# Credits and licences

## The licence of VINCØ in plain words

VINCØ is free to use and its source is open to read, but it is not for sale. The binding text is the
[PolyForm Noncommercial License 1.0.0](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md). This page says how its author, BattleOnTheRock, understands "commercial" for VINCØ,
and gives some permissions beyond the licence.

### Why a licence of its own

A lot of private time goes into this project. The developer likes doing that, gives the result away free of charge and is glad when others
use it, but not so that others can sell it and earn money with it. By now VINCØ also holds things nobody else has offered so far, and
larger roleplay providers may be interested in them. They are welcome to ask.

### What everybody may do, free of charge

- Play with VINCØ, alone or with friends.
- Read the code, learn from it, change it, build on it.
- Fork it and share it, changed or not, as long as nobody pays for it. The licence and the line that begins with "Required Notice:" go along.
- Take parts of it into another free project. Those parts stay under this licence; name where they come from.

### What needs the author's permission in writing first

Every use that is meant to bring in money or another paid advantage, with all of VINCØ or only a part of it. For example:

- selling VINCØ or parts of it, alone, in a bundle or behind a paywall, a paid tier, paid early access or paid download links;
- using it, or parts of it, on a roleplay or other game server that sells anything: slots, a place on the whitelist, ranks, items, currency,
  subscriptions, sponsorship, or "donations" that bring an advantage;
- offering it as a service: hosting, installing, adapting or supporting it for money;
- building it, or parts of it, into a commercial product.

Ask by opening an [issue](https://github.com/BattleOnTheRock/VINCO/issues) with the title "Commercial licence". Do not write prices or
private details there; the rest is settled directly.

### Permissions beyond the licence

The author gives these permissions in addition to the licence. They hold for as long as you keep to the licence otherwise.

1. **Videos and streams.** You may show VINCØ in videos, streams, pictures and articles and earn money with them, for example through
   advertising on the platform.
2. **Shared costs.** A private server that only shares its running costs among its players, and gives nobody an advantage for paying, is not
   commercial.
3. **Your own mods.** You may write Lua mods and plugins for VINCØ and give them away free of charge. Mods carry the same licence as VINCØ, the PolyForm
   Noncommercial License 1.0.0: this holds for all that come with VINCØ and for every mod that contains our code, our examples or parts of the SDK. What you
   wrote yourself stays your work. A mod without any of our code is yours alone, but it only runs with VINCØ, and VINCØ may not be used to earn money. So
   selling mods for VINCØ, or using anybody's mods for VINCØ commercially, needs permission in every case.
4. **Tables.** The permissions of the licence also cover the rights in our own collections (names, hashes, places), as far as such rights exist. Tables of others keep their licences: [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md).

### Name and logo

The licence does not cover the name VINCØ and its logo. Forks are welcome. Give yours a name of its own and say that it is based on VINCØ,
so that nobody mixes the two up.

### What does not belong to VINCØ

**The picture libraries** (vehicles, people, animals, weapons, props, clothing) and some tables come from other makers and are excluded from
our licence, wherever they are shown, the galleries included. We cannot give you rights in them. If you want to use them outside VINCØ, or for money, ask
their makers, who are named in [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md). If one of the pictures is yours and you do not want it here, open an issue and it will be taken out.

Grand Theft Auto, its names, pictures and contents belong to their owners. VINCØ contains no code of the game. Libraries and open data keep
their own licences, listed in [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md); who inspired VINCØ is in [CREDITS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/CREDITS.md).

## Credits: who inspired VINCØ

VINCØ stands on what other people found out and published. They showed the way, and this page thanks them. **None of their code is in VINCØ.** What is included from
others, the libraries, open data, lists and pictures, stands with its makers and licences on another page: [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md).

All projects here are independent. They have no part in VINCØ and cannot help with it: please bring questions and faults to
[VINCØ's own issues](https://github.com/BattleOnTheRock/VINCO/issues).

### How VINCØ came about

VINCØ began in December 2026 as a menu on [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich. The versions 0.3.4 to 0.10.0 were built on it and also held
adapted parts of other projects; the notices of those versions name them.

**For 1.0.0 every part that came from another project was written anew.** One side read the originals and wrote down what the code has to do and which facts it needs. The
other side built it from these descriptions alone, without the originals, with tests of its own. Before the release the finished source was compared with the originals.

Names, numbers and arguments of the game's functions come from the GTA VI NativeDB ([NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#gta-vi-nativedb)). A few rows need functions of the game that have no such
entry. They run on build 1.0.2.1 only, and only after the first bytes of each function were compared with that build; on any difference nothing is called.

The code was written with the help of an AI coding assistant (Claude Code), by the plans, decisions and tests of VINCØ's author.

**Name and logo.** The logo was made with an AI picture program. Name and logo stay reserved: they are not covered by the licence ([LICENSE-EXPLAINED.md](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE-EXPLAINED.md#name-and-logo)).

### Inspired by

#### Hooks, menus and tools

| Project | By | What VINCØ learned from it |
|---|---|---|
| [ViceHook](https://github.com/0x000NULL/vicehook) | Ethan Aldrich and contributors, among them XandarNull and Woovie | How to reach the game's script machine and call its functions, how to load plugins and draw over the game, a console and a tracer for them, and what a Lua interface for mods can look like. VINCØ keeps the names of that first Lua interface, so that mods written for it go on working. Its list of the story's mission starts and the numbers of ten marker colours are included: [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mission-starts) |
| [Kerosene](https://github.com/ACDevkit/Kerosene) | ACDevkit and the Kerosene contributors, among them realKarasu, Storm, SixEyedVixen, nvianin, Maxello1, akarakalp, Gamen0ut, dschmidt10, D-E-N-U, chendaleiQ, Daniel210191, codeApe-7, Syarx, DeVerino-DVR and Maksim1235678901 | Money as a transaction of the game, body armour, items, weapon parts, clothes and looks, the training values, weather, self-driving along the route, sirens, tyres and stance, six stars, running indoors, the riot, the one shake that moves the view, the taxi look of two cars, and the rules behind the mod *Bounty*. Some of its lists are included: [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#kerosenes-lists) |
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
| [street-names](https://github.com/DarthPotato/street-names) and [gta6-mod-research](https://github.com/DarthPotato/gta6-mod-research) | DarthPotato and the Street Names authors | How the game names a road. The names of the roads are included: [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#street-names) |

#### Facts from projects under the GPL

None of their code is in VINCØ 1.0.0. What it uses are facts: which function does what, where the game keeps a value, what somebody saw in the game.

| Project | By | What VINCØ learned from it |
|---|---|---|
| [VODKA](https://github.com/skuza-oss/vodka) | skuza and contributors | How a layer loads mods and reads keys and pads, pause and menu states, the state of the weather, how full streets and pavements are |
| ScriptHook VI | modpapi | What a request for a vehicle has to hold and where a task keeps its state. Its database of functions is a part of VINCØ: [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md) |
| worldsmith, as used in [palmline](https://github.com/Raxu14/palmline) | **worldsmithh and the worldsmith contributors**; Raxu14 | How the game books things into the inventory and how a garage is laid out: the way behind copying a car into a free spot |
| [save-garage](https://github.com/NotHGM/save-garage) | NotHGM | Sizes of money boxes and garage items in saves; which vehicles a boost does not agree with |
| [neon-tide](https://github.com/NeonTideVI/neon-tide) | NeonTideVI | That a normal car can wear the look of a police car |
| [ghst-trainer](https://github.com/ghstace/ghst-trainer) | ghstace | That the ways of travelling to the waypoint and cleaning a vehicle work in the game |
| HelpMe, LPDFR | keiranross; LPDFRMOD | What makes up a siren with its lights, the hose of the fire service, burning vehicles |
| larp and its forks, VIctory and its forks | LarpCity and others | How the game runs on a PC at all, and in which folders the layers look for mods |
| Protagonist Swap Mod | its author | In which order the game puts on a look |

#### Research, lists and names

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

#### Ideas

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

### Pictures

The pictures in the libraries were made by others:

- **clothes:** viced.gg (WAN Interactive Network) and gtafits.com (Akrew)
- **vehicles, people, animals, props and weapons:** six.mics.dev and gta6.house
- **62 pictures of food, drinks and small things:** our own, drawn by `tools/draw_goods.py`
- **many props, people without a picture until now, single vehicles and animals:** [gta6.gg](https://gta6.gg/models/) with [LeonidaPedia](https://leonidapedia.wiki/)
- **184 of the props:** VicePreviews by afkarxyz

Thank you for letting everybody see what they are about to choose! What holds for these pictures: [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#pictures-in-the-libraries).

### Special thanks

- **To cyberleak** – none of this would exist without you. Thank you for opening the door.
- **To every GitHub creator and contributor** – the reverse engineers, native hunters, tool builders, testers and everyone who shared research, dumps, scripts and fixes in the
  open. Every menu row in VINCØ stands on work you published for free.
- **To all the keyboard pirates out there** – everyone who helped, tested, reported bugs and kept digging when things broke.
- **No paywalls, no gatekeepers, no exclusives** – just people sharing what they know.

Is somebody missing, or named in a way they do not like? Please open an [issue](https://github.com/BattleOnTheRock/VINCO/issues).

## Notices: the parts of VINCØ that belong to others

VINCØ itself (its code, Lua mods, texts, its own tables and pictures) is offered under the PolyForm Noncommercial License 1.0.0:
[LICENSE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md). The parts on this page belong to others and are not covered by that licence. Where their makers gave a licence, it
goes on to hold, and the limits of VINCØ's licence do not apply to these parts: whatever their licences allow, they still allow.

- **Which licence holds for which file:** [licences.tsv](https://github.com/BattleOnTheRock/VINCO/blob/main/licences.tsv) in the repository. Every published file is in it exactly once, and `tools/check_licences.py` checks that.
- **Who VINCØ learned from,** without holding their code: [CREDITS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/CREDITS.md).
- **Passing VINCØ on,** changed or not? Pass this page on as well. It holds every licence text you need for the parts of others.

### At a glance

| Part | By | Licence | Where |
|---|---|---|---|
| [MinHook](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#minhook) 1.3.4 | Tsuda Kageyu; Vyacheslav Patkov | BSD 2-Clause | inside `VINCOHook.dll` |
| [Lua](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#lua) 5.4.9 | Lua.org, PUC-Rio | MIT | inside `VINCO.asi` |
| [miniz](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#miniz) 3.0.2 | RAD Game Tools and Valve Software; Rich Geldreich and Tenacious Software LLC | MIT | inside `VincoStudio.dll` |
| [GTA VI NativeDB](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#gta-vi-nativedb) 0.6.0 | modpapi and the GTA VI NativeDB contributors | CC BY 4.0 | names of the game's functions |
| [GTA 6 hash database](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#gta-6-hash-database) | NotHGM | MIT | names of models, clothes and parts |
| [Kerosene's lists](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#kerosenes-lists) | ACDevkit and the Kerosene contributors | MIT | names and groups of models, names of vehicle parts |
| [Mission starts](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mission-starts) | Ethan Aldrich | MIT | 149 starting points of the story's missions |
| [Colours of markers](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#colours-of-markers) | Ethan Aldrich | MIT | the numbers of ten colours for markers on the map |
| [Street Names](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#street-names) 0.7.0 | the Street Names authors | MIT | names of roads |
| [Map data](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#map-data) | gtadb.org and contributors; fbritoferreira and contributors | CC BY 4.0 | places, regions, positions |
| [Pictures in the libraries](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#pictures-in-the-libraries) | viced.gg, gtafits.com, six.mics.dev, gta6.house, gta6.gg with LeonidaPedia, VicePreviews | not ours: ask the makers | `thumbs/`, and shown in the galleries |
| [Tables without a stated licence](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#tables-without-a-stated-licence) | ragetools | not ours: ask the makers | two lists of the menu |

### Libraries

#### MinHook

[MinHook](https://github.com/TsudaKageyu/minhook) 1.3.4 by Tsuda Kageyu (commit `c3fcafdc10146beb5919319d0683e44e3c30d537`) lets the hook change where a
function of the game leads. It holds the Hacker Disassembler Engine by Vyacheslav Patkov. Fetched when VINCØ is built, used unchanged.
Text: [BSD 2-Clause](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#bsd-2-clause).

#### Lua

[Lua](https://www.lua.org) 5.4.9 by Lua.org, PUC-Rio, runs the Lua mods. Fetched when VINCØ is built and checked by its SHA-256
(`2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6`), used unchanged.
Text: [MIT](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mit-licence).

#### miniz

[miniz](https://github.com/richgel999/miniz) 3.0.2 by RAD Game Tools and Valve Software, Rich Geldreich and Tenacious Software LLC, only its unpacking part
(`studio/third_party/miniz/`), reads compressed data for the 3D preview. Used unchanged.
Text: [MIT](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mit-licence).

### Open data

#### GTA VI NativeDB

`data/natives-1794606036.json` is the GTA VI NativeDB 0.6.0 of ScriptHook VI by modpapi and its contributors, licensed under [CC BY 4.0](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#cc-by-40) and
included unchanged (commit `013488cf5df54dd37fa4eea86fb6bb32750ad223`; the project's page is no longer online). Its SHA-256:
`d39da56e9d8fc8e50b5799d1bf8130b9c81d79a2a9a03be53afb0f5cf0cbbd88`. A copy of the licence lies beside it: `data/LICENSE-nativedb`.

Made from it, and under the same licence:

- `sdk/vinco/natives.h`, `hook/native_table.inc` and `menu/luanatives.h`, by `tools/native_lists.py`. Changed: put into other forms, sorted, some types and names corrected;
- `menu/used_natives.inc`, by `tools/used_natives.py`. Changed: only id and name of the functions the menu calls;
- `data/natives-compat-1794606036.json`, a list of ours. Changed: only the 224 functions that got a name in 0.6.0, each with its older name;
- `examples/vinco-api.lua`, which holds the names, too, together with VINCØ's own functions by BattleOnTheRock.

The corrections stand in `data/natives-corrections.tsv`. They are VINCØ's own work, by BattleOnTheRock, and offered under CC BY 4.0 as well, so that the database can take them over.
The licence covers the rights its contributors hold in the database, and nothing of the game.

#### GTA 6 hash database

`data/reference/nothgm/vehicles.tsv`, SHA-256 `f3cbfe65646c58228d9b2a3e10129a48bd917b20cc5f7498e67705a613820042`, comes from
[gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) by NotHGM (commit `66a512b7943ac226c3d1a6764b65f2f2eeac1410`). Changed: line ends only, so the
checksum is that of our copy. From the same collection come, changed:

- names of models in `VINCO_ModelNames.tsv`: only names that NotHGM read from the game's files (marked `game-files` there). Changed: chosen, put together with other names, sorted into groups of our own;
- `VINCO_Workshop.tsv`: names of vehicle parts. Changed: only the parts of vehicles, made readable;
- `VINCO_Clothing.tsv`, its part one: names of clothes. Changed: only clothes, name and variant apart;
- `menu/clothes_words.h`: which top is a tank top, a crop top or a corset follows the names of the goods there, which NotHGM found in saves and in the running game. Changed: only the kind is kept;
- `data/names/weapons.tsv`, the weapons, and made from it most names in `menu/weaponlist.h`. Changed: only weapons chosen, a plain word for the class, some under a name of our own, sorted into groups of our own.
- `mods-builtin/scripts/better-life/parts/gun-law/guns.txt`, 62 guns of that list. Changed: only key and name, and a class of our own.
- `mods-builtin/scripts/better-life/parts/prison/guns.txt`, the same 62 guns. Changed: only key and name.
- `mods-builtin/scripts/outbreak/guns.txt`, the same 62 guns. Changed: only key and name.
- `mods-builtin/scripts/better-life/parts/inventory/signs.txt` and the list in `tools/bag_food.py`: 76 things to eat, drink, smoke and take. Changed: only key and name; the symbols are ours.
- `mods-builtin/scripts/better-life/parts/shops/guns.txt`, what the gun shop sells, chosen from that list. Changed: only key and name, a plain word for the class, and prices of our own.
- `mods-builtin/scripts/probe/arms.txt`, the same weapons for the test version. Changed: taken from `menu/weaponlist.h`, only hash, name and heading.
- `mods-builtin/scripts/better-life/parts/home/pieces.txt`, the furniture: which key belongs to which thing was found with these names and with those of Kerosene's lists below. Changed: no name is kept, only the keys; choice, names, groups and prices are ours, the sizes were read from the game's files.

Text: [MIT](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mit-licence).

#### Kerosene's lists

From the lists of [Kerosene](https://github.com/ACDevkit/Kerosene) 0.13.5 (commit `82374acb6b520dece58300832f698b4c13b481c9`) and of its fork
[Riptide](https://github.com/Dev-gu/Riptide) 1.16.2, whose licence names the same holders:

- `VINCO_ModelNames.tsv`: names of people, animals and some props, the groups of the vehicles and of most props. Changed: chosen, joined with other names, sorted into groups of our own;
- `VINCO_Workshop.tsv`, the rows that end with `Kerosene`: names of vehicle parts. Changed: only number and name of the parts are kept;
- `tools/studio_models/vehicles.tsv`, and so `studio/data/model_index.inc`: the rims and tyres of 225 vehicles. Changed: only the first rim and the first tyre are kept;
- `mods-builtin/scripts/better-life/parts/needs/main.lua`: which things of the game are food or drink. Changed: only their numbers are kept, sorted into groups of our own.
- `mods-builtin/scripts/better-life/parts/home/pieces.txt`: some of the keys were found with these names, as said above.
- `tools/goods_pictures.tsv`, the goods that have a picture. Changed: only key and name; which picture belongs to it, and why, is ours.
- `mods-builtin/scripts/better-life/parts/inventory/signs.txt` and the list `THINGS` in `tools/bag_food.py`: tools, valuables, finds and papers. Changed: only the keys; the symbols are ours.

Text: [MIT](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mit-licence).

#### Mission starts

The 149 starting points of the story's missions in `menu/mission_starts.h` were read out of the game's scripts by [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich.
Changed: only the form.
Text: [MIT](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mit-licence).

#### Colours of markers

Which ten numbers of the game stand for the colours of markers on the map in `menu/marker_colours.h` was found out by [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich.
Changed: only the form.
Text: [MIT](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mit-licence).

#### Street Names

The codes and names of the roads in `menu/street_data.h` and the labels of the streets in `mapnames/10-leonida.tsv` come from
[street-names](https://github.com/DarthPotato/street-names) 0.7.0 by the Street Names authors. Changed: water, state, counties and outlines left out, one name written in capitals.
Text: [MIT](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#mit-licence).

#### Map data

Both collections are licensed under [CC BY 4.0](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#cc-by-40):

- **GTA VI Landmarks Data**, (c) 2025-2026 gtadb.org and contributors: <https://map.gtadb.org>, <https://github.com/rolux/gtageolib>, <https://github.com/rolux/gtadb.org> (commit `b7b52ed3a8ed2d937ec0df53d6672f280b7ad0dd`, 2026-12-29)
- **Open GTA 6 Map**, (c) 2026 fbritoferreira and contributors: <https://github.com/fbritoferreira/gta6> (commit `79416f554b6412a4438cdbde24302a6b7cd28945`, 2026-12-27). Map data from Open GTA 6 Map (fbritoferreira), CC BY 4.0

| File | From | What we changed |
|---|---|---|
| `data/maps/geocoding.json`, SHA-256 `180bef04ce01665dc3cc2774c646342b870ad25c2c3d793cb399dfda6363dc1d` | the first, gtageolib 0.4.1 | nothing |
| `mods-builtin/scripts/better-life/parts/map-markers/places.txt` ("the list above") | both | only open places with a position; joined, sorted into 46 kinds, names shortened, the heights of the helicopter pads measured by us; no texts or pictures |
| `mods-builtin/scripts/better-life/parts/map-markers/finds.txt` | the second | things to find and to do: only name, position and kind, sorted into 22 kinds of ours, names shortened; nothing of missions, events and requests, no texts or pictures |
| `menu/travel_goals.h`, `menu/landmarks.h` | the list above | places chosen, some names shortened |
| `mods-builtin/scripts/courier/goals.txt`, `mods-builtin/scripts/taxi/goals.txt` | the list above | places chosen, some names put into a sentence |
| `mods-builtin/scripts/better-life/parts/city-rhythm/malls.txt` | the list above | shopping centres chosen, only name and position |
| `mods-builtin/scripts/better-life/parts/injuries/clinics.txt` | the list above, one of them the first | twelve clinics chosen, positions rounded to metres |
| `mods-builtin/scripts/probe/places.txt` | the list above | the kinds of shops and offices the test version looks at: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/court/places.txt` | the list above | courts, law firms and a bondsman: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/court-office/places.txt` | the list above | two courthouses: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/gun-law/places.txt` | the list above | gun shops, shooting ranges and police stations: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/bleeding-out/hospitals.txt` | the list above, one of them the first | twelve hospitals: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/hospital/hospitals.txt` | the list above, one of them the first | twelve hospitals: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/prison/stations.txt` | the list above | police stations: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/traffic-law/cameras.txt` | the list above | places of the speed cameras: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/city-rhythm/venues.txt` | the list above | stadiums and race tracks: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/city-rhythm/volunteer.txt` | the list above | places to help for nothing: chosen, only name and position |
| `mods-builtin/scripts/police-duty/stations.txt` | the list above | police stations: chosen, only name, position and ground |
| `mods-builtin/scripts/train-driver/stations.txt` | the list above | stations: chosen, only name, position and ground |
| `mods-builtin/scripts/city-jobs/hospitals.txt` | the list above | hospitals: chosen, only name, position and ground |
| `mods-builtin/scripts/city-jobs/stations.txt` | the list above | fire stations: chosen, only name, position and ground |
| `mods-builtin/scripts/city-jobs/lines.txt` | the list above | bus stops, put into lines: chosen, stops of a street put in order |
| `mods-builtin/scripts/city-careers/depots.txt` | the list above | where the careers begin, the evening school and places to help: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/work/centres.txt` | the list above | six community centres as job centres: chosen, only name, position and ground |
| `mods-builtin/scripts/courier/shops.txt` | the list above | shops to fetch from: chosen, only name, position and ground |
| `mods-builtin/scripts/taxi/stops.txt` | the list above | goals of fares: chosen, only name, position and ground |
| `mods-builtin/scripts/my-plane/fields.txt` | the list above | airfields and helipads where a plane of your own may stand: chosen, some names shortened, with a short name, a radius and a rent of our own |
| `mods-builtin/scripts/air-service/fields.txt` | the list above | places to land and to show: chosen, only name, position and ground |
| `mods-builtin/scripts/harbour/quays.txt` | the list above | quays: chosen, only name, position and ground |
| `mods-builtin/scripts/my-boat/quays.txt` | the list above | marinas and boat ramps: chosen, only name, position and ground |
| `mods-builtin/scripts/city-hack/machines.txt` | the list above | cash machines: chosen, only name, position and ground |
| `mods-builtin/scripts/cases/places.txt` | the list above | places of the stories: chosen, only name, position and ground |
| `mods-builtin/scripts/collector/places.txt` | the list above | pawn shops and jewellers: chosen, only name, position and ground |
| `mods-builtin/scripts/collector/maps.txt` | the list above | the places of the treasure maps; the riddles are our own: chosen, only name, position and ground |
| `mods-builtin/scripts/riddles/places.txt` | the list above | places a riddle may lead to: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/casino/places.txt` | the list above | three casinos: chosen, only name, position and ground |
| `mods-builtin/scripts/match-day/grounds.txt` | the list above | four stadiums: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/passport/sights.txt` | the list above | the sights, put into round trips: chosen, only name, position and ground |
| `mods-builtin/scripts/better-life/parts/home/homes.txt`, and four of its homes in `menu/estate_probe.inc` | both | places chosen, only the position kept; the names, prices and texts of the homes are ours |
| `mapnames/10-leonida.tsv` | the first; labels of the streets: Street Names | positions, angles, size classes and free room of the words worked out from its shapes and roads |
| `menu/region_data.h` | the first | the pieces of a place put together into one border, positions rounded to metres |

### Pictures in the libraries

The pictures of vehicles, people, animals, weapons, props and clothes in `thumbs/` were made by others. They are excluded from the licence of VINCØ, wherever they are
shown, the pictures of our menu in the galleries (`docs/gallery-1.0/`, `docs/gallery/`, `docs/gallery-0.4/`) and on the pages included. We cannot give you rights in them. If you want to use them outside VINCØ, or for money, ask their makers:

| Pictures | Made by | What they say |
|---|---|---|
| clothes (`thumbs/clothing_*`) | viced.gg (WAN Interactive Network) and gtafits.com (Akrew) | free of charge with this credit (since 2026-12-12) |
| vehicles, people, animals, props, weapons (all other pages) | six.mics.dev and gta6.house | no licence stated |
| 9,711 of them: 9,408 props, 226 people, 71 vehicles, 6 animals | [gta6.gg](https://gta6.gg/models/) with [LeonidaPedia](https://leonidapedia.wiki/), rendered from the models of the game (taken 2026-12-28; trimmed and made smaller, two of them grey) | no licence stated |
| 34 of the animals | made by us from the pictures of the same or a related animal above, 11 of them in other colours (2026-12-28) | the rights in the pictures they are made from stay with their makers |
| 184 of the props | VicePreviews by afkarxyz | no licence stated |
| goods (`thumbs/goods_*`): food, tools, valuables, cards, animals | copies of the pictures above. Which one is copied: `tools/goods_pictures.tsv` | as the picture that is copied |
| 62 pictures on the same pages, `drawn/...` in that table: glasses, bottles, plates, kitchen goods, coins, jewellery | BattleOnTheRock, drawn by our own program `tools/draw_goods.py` | ours, under the licence of VINCØ; made without any picture of the game or of others |

Thank you for letting everybody see what they are about to choose! `VINCO_Thumbs.tsv`, which says what picture is where, is ours.
If one of the pictures is yours and you do not want it here, open an [issue](https://github.com/BattleOnTheRock/VINCO/issues) and it will be taken out.
What the pictures show belongs to the game and its owners (below).

### Tables without a stated licence

The maker of these collections published them without saying what others may do with them. The tables are excluded from the licence of VINCØ. We name the maker and cannot
give you rights in them; if you want to use them elsewhere, ask the maker. Single facts in them, such as the name of a thing in the game or its number, belong to nobody.

| File | What it holds | By |
|---|---|---|
| `menu/interior_sets_data.h` | which furnishing belongs to which of 687 rooms | ragetools, [vi-data](https://github.com/ragetools/vi-data) (commit `83e3ab27f58fd6afef54bd1ba0d0a09052468b33`) |
| `VINCO_Clothing.tsv`, only its part two | names of 566 clothes that the [GTA 6 hash database](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md#gta-6-hash-database) does not name | the same |

If one of these collections is yours and you do not want it here, open an [issue](https://github.com/BattleOnTheRock/VINCO/issues) and it will be taken out.

### The game, the layer, the fonts

- Grand Theft Auto, GTA VI, Vice City and Leonida belong to Rockstar Games and Take-Two Interactive. VINCØ contains no code and no files of the game; you need your own copy of it.
  Names of models, items and places, and what pictures show of the game, come from the game: all rights in them stay with Rockstar Games and Take-Two.
  VINCØ is not affiliated with them.
- The compatibility layer that starts the game on a PC is not a part of VINCØ. VINCØ is tested on [VODKA](https://github.com/skuza-oss/vodka) by skuza. Each layer belongs to its authors.
- No font is included. VINCØ draws with Segoe UI and Bahnschrift, which come with Windows.
- The name VINCØ and its logo are not covered by any licence on this page: see [LICENSE-EXPLAINED.md](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE-EXPLAINED.md).

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
