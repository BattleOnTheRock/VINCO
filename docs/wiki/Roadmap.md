# VINCØ roadmap

Where VINCØ comes from, what 1.0.0 is, what is still to be confirmed, and what comes next.

**The goal:** a platform for mods in the story mode of GTA VI – a menu, a mod loader and a Lua platform in one – that does what it
says and can be trusted with your save.

> [!NOTE]
> This page names steps and what each step has to reach. It names no dates, because nobody can promise them. A box is ticked only
> when the point is in a release and can be checked.

| [Where it comes from](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#where-it-comes-from) | [What 1.0.0 is](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#what-100-is) | [Still to be confirmed](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#what-is-still-to-be-confirmed) | [After 1.0.0](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#after-100) | [Later](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#later) | [Not planned](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#decided-not-to-be-done) | [Done](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#done-on-the-way-to-100) |
|---|---|---|---|---|---|---|

## Where it comes from

| Version | Date | What it was |
|---|---|---|
| 0.3.4 | 2026-12-14 | a **mod menu** on top of ViceHook by Ethan Aldrich, with picture libraries |
| 0.4.x | 2026-12-18 | more rows, workshops, money and garages; first steps on VODKA |
| 0.5.x | 2026-12-19 | a new menu layout and the first built-in Lua mods with guides |
| 0.6.0 to 0.8.0 | 2026-12-19 and 20 | **widgets**: speedometer, weather, navigation, route arrows on the road |
| 0.9.0 | 2026-12-20 | a **mod loader** that can be cared for: script manager, permissions, live reload, diagnostics, rollback, a wiki |
| 0.10.0 | 2026-12-20 | a test build, withdrawn |
| 1.0 Preview Alpha (1.0.0) | December 2026 | the **platform**: menu, mod loader and Lua platform, on a hook of its own, with a [licence](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md) of its own. |
| **1.1** (1.1.0) | December 2026 | **everyday life and the law**: record, permits, steady jobs, offices, things of your own that stay, mods that follow your saves, police work, first aid, real places of the game, a mod manager, one look for all windows. *The newest version and the one to use. Partly stable: some of what is new is untested* |

**Every version before 1.1 is outdated and superseded.** They get no more fixes, and we clearly advise against using them any longer:
[why, and what to do](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.1.0.md#older-versions-are-outdated).

## What 1.0.0 is

The largest release so far, and the step from a menu to a platform. The complete list: [docs/releases/1.0.0.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.0.0.md).

| Part | In 1.0.0 |
|---|---|
| **Menu** | five full-screen studios, a mod library, two looks and a calm skin, English, German and Spanish, an assistant for the first start |
| **Mod loader** | one list for all mods with search, sets and a check for problems; bundles whose parts have their own switches; a mod with an error ends alone and cleans up after itself |
| **Platform** | a [documented Lua API](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md): widgets, notifications, questions, conversations, map places, voices, apps on the phone; a test language for mods |
| **Mods** | twenty-one of the author's own, among them *Better Life* with 49 parts ([docs/MODS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MODS.md)) |
| **Quality** | a script that tries the menu and every mod inside the game and writes a report |
| **Own code** | the hook, the loader and the menu: every part that came from another project was written anew. Who showed the way: [CREDITS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/CREDITS.md) |

The number 1.0 stands for the platform being complete in its parts. **It does not say that everything is confirmed.** That is why the
release is called *Preview Alpha*: it is the newest version and the one to use, but much of it is a first stage and has had little real play time.

## What is still to be confirmed

The old plan said: *1.0 has to run smoothly – every feature specified, tested in game and safe to switch on.* Measured by that, 1.0.0 is not
there yet. As of 2026-12-24; the numbers of rows are in [docs/FEATURES.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/FEATURES.md):

| Old criterion for 1.0 | State | What is missing |
|---|---|---|
| Every feature specified | **not met** | some features have a [specification](https://github.com/BattleOnTheRock/VINCO/blob/main/specs/features.toml), most rows have none |
| Every feature tested in game | **not met** | about half of the rows are confirmed, and that with the versions before the new program. All Lua mods are still in testing |
| Safe to switch on | **partly** | new things are off at first, risky rows ask, there is a rollback. That every mod gives everything back is tested by script, but not yet watched in long sessions |
| Runs smoothly | **not shown yet** | the known causes of stutters and of the crash after a failed game function are fixed; nobody has measured long sessions with 1.0.0 |
| *New:* the automatic test in the game ends without open faults | **not met** | three long runs on 2026-12-22 with the test builds. A complete run with the new program on 2026-12-24: 5,718 checks passed, 31 failed, 257 need a person to look, 21 were skipped. Part of the failures were faults of the tests. What is mended since waits for the next run, and faults of the mods are open: [known issues](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/KNOWN-ISSUES.md#known-not-to-work) |
| P0, P1 and P2 of the old plan | **met** | all points are [done](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#done-on-the-way-to-100) |

## After 1.0.0

### Built since 1.0.0, out with 1.1.0

As of 2026-12-30. All of it is in the source and passes its tests outside the game; **it is in 1.1.0. Each mod went through its own test in the game and single parts were tried by hand, a complete run has not been made**.
What each point does today, and what the game has shown: [the release page](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/releases/1.1.0.md).

| Built | What it is | What the game still has to show |
|---|---|---|
| **Everyday life and the law** | the plan of [docs/ROADMAP.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/ROADMAP.md): the register with ways out, *Gun permits*, a steady job, *City careers*, offices, a ledger, *Car dealers*, hunting, *Neighbours* | each part played from beginning to end, without a trace when it is switched off |
| **Things of your own** | cars, planes and boats that stay where you leave them, land, docks and airfields, *Doors* | planes that stand straight, a pass that keeps the guards quiet, a restart of the game in between |
| **Things to do** | *City hack*, *Strange Leonida*, *Casino night*, *Your channel*, *Match day*, *Stamp book*, *Two lives*, *First week* | everything |
| **Police, injuries and real places** | stops in steps, a sobriety test, a strip and a half roadblock, first aid, the ambulance, a hospital, a police station and a cell block of the game, counters where you are served | the ambulance after an arrest that hurt you, and each piece played for longer |
| **A mod manager** | the mod library with pictures, needs, order, profiles and a check | whether it is quick to use with many mods of others |
| **Outbreak**, **Hits and falls**, **Film**, *Camper van*, *Inventory* | new mods and parts, off at first | longer play |
| **Your saves** | a copy before anything changes, mods that go back with an older save, a protection you can switch on, a page for the copies | loading an older and a later save in play |
| **For people who write mods** | Lua interface 1.1 with a [list of changes](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-changes.md), needs and conflicts between mods, permissions with reasons, screens, places, a ledger, templates, a [first mod step by step](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/first-mod.md) | mods of other people |
| **Mods made for other loaders** | which ones run is in [docs/COMPATIBILITY.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/COMPATIBILITY.md) | a real one in the game |
| **One style for all widgets** | weather, speedometer, navigation and the story's values in the same design, in all six looks | whether they can be read in the sun and at night |
| **The minimap follows what you do** | only your goals at the edge, no sign on top of another, a zoom for each situation | a soft zoom at high speed |
| **Route arrows, finer** | on your side of the road, with bend and slope, an early sign and a mark at the goal | bends, bridges and crossings, by day and at night |
| **The phone** | pictures in the apps, four more apps | the change to the game's phone when a call of the story comes |
| **Your car as it is** | a part the game refused is not offered again, real paint in the 3D picture | that no part in the list is refused |
| **More languages** | another language from a [text file](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/TRANSLATING.md) | somebody who adds one |

### 1.0.x · Confirm and fix

It is reached when every box is ticked. A box that is met in the source, like the last one, stays open until a release has it:

- [ ] The new hook has been used on VODKA in long sessions: menu, plugins, reload with Insert, no stop of the game and no lost setting
- [ ] The update from 0.10.0 has been watched, by script and by hand: settings are there, the old version is off, going back works
- [ ] The automatic test runs through the whole menu and all mods in the game, and every failed check is fixed or explained in the
      [known issues](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/KNOWN-ISSUES.md)
- [ ] Every Lua mod and every part of *Better Life* has been played by a person, and [docs/MODS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MODS.md) says *confirmed* or what is wrong
- [ ] Every row marked *Testing* is confirmed in game or listed as a known issue
- [ ] Money, homes and contracts of *Better Life* survive saving, loading, death and a restart of the game with the right amounts
- [ ] Three hours of play in one go with *Better Life* and the widgets on: no crash report, and the frame rate at the end is the one of
      the beginning
- [ ] Every feature that changes the save has a specification with an undo
- [ ] A native speaker has read the Spanish texts, and no message is left in English only
- [ ] MinHook 1.3.4 and Lua 5.4.9 are in, with all tests passing

The version that reaches this drops the words *Preview Alpha* from its name.

### Online protection 0.1

Online mods appear in growing numbers; VINCØ stays single-player. The first version has to do this:

- [ ] It recognises an online session and then blocks the menu's functions and all Lua mods
- [ ] Back in the story everything works again, without a restart
- [ ] It says on the screen and in the log why the menu is locked
- [ ] It cannot be switched off by a mod
- [ ] It sends nothing and asks no server
- [ ] A test proves the lock without anybody having to go online

How it works in detail is decided while it is built.

### After that · Deeper, not wider

In this order of importance, not in fixed versions. Each point starts when what it needs is confirmed in the game.

| Step | What it brings | Done when |
|---|---|---|
| **Better Life goes deeper** | the things to do and the consequences are built and wait for the game: a prison with a real day, a record and a court, parts of town that remember you, jobs, camping, storms. Next comes [everyday life and the law](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/ROADMAP.md): a record with a way back, gun permits, steady jobs, offices, money, car dealers and hunting, in five waves. What is [left out so far](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#left-out-of-the-mods-so-far) waits for proof | each part can be played from beginning to end and leaves no trace when it is switched off |
| **For people who write mods** | an API with version numbers and a list of changes, a template for a bundle, mods that offer places and jobs to each other | a mod written for one version still runs on the next, checked by a test |
| **One style for all widgets** | weather, speedometer and navigation in the same design as the new widgets | every widget exists in all looks and is readable in the sun and at night |
| **The minimap follows what you do** | at its edge only the goals you have marked; everything else shows while it lies inside the map and goes when you have passed it. The zoom follows the situation: on foot, by car, before a turning, in the air | nothing piles up at the edge, and the zoom changes softly, without going back and forth |
| **Route arrows, finer** | arrows that follow the bend and the slope of the road, come and go softly, announce a turning early and end in a mark at the goal | they lie on the right lane in bends, on bridges and at crossings, by day and at night |
| **The phone** | the change between the game's phone and ours confirmed in the game, pictures in the apps (cars, the card of your licence) | a call of the story still comes first, every time |
| **Your car as it is** | only parts that fit are offered, real paint in the 3D picture | no part in the list is refused by the game |
| **More languages** | other languages from a text file, as the map names already work | somebody adds a language without building VINCØ |

## Later

Ideas, not promises. More of them, sorted by mod: [docs/MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md). The plan for *Better Life* after 1.0, with a [second round of ideas](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/ROADMAP.md#second-round-air-water-culture-two-lives): [docs/ROADMAP.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/ROADMAP.md).

| Idea | State |
|---|---|
| **Rear-view mirror and reversing camera** | the real mirror works since 2026-12-22 (needs ray tracing). The reversing camera turns the whole view; as a small picture it stays empty so far |
| **Talking to story people in free roam** | later. Until then the game's own options are the only ones with them, so that missions start and run as they should |
| **Face, hair and height** | body and height can be changed in Labs. The face would need a change to the running code of the game |
| **Models that are not in the game** | open question, needs research and a clear warning |
| **VINCOHook on other builds** | the hook of our own is in 1.0.0, for one build of the game. A layer that hides the differences between builds is an idea |
| **Mods made for other loaders** | [built, in testing](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#built-since-100-out-with-110). Next: try real ones in the game, and add the functions they miss most |

### Left out of the mods so far

Looked at while the mods grew, and not built. Most of it waits for proof of what this build of the game can do.

| Left out | Why |
|---|---|
| Rooms you can walk into: cells, a hospital, the hall of the court, your home, your shop | the mods stay at the door until the game has shown for each room that you get in and out again |
| A garage of your own for bought cars | no safe way into a garage is known. A car stays where you park it instead |
| Horns, water from the fire engine | no function of the game is known for it |
| Both sides of the hazard lights at once | the game shows one indicator at a time, so the two sides take turns |
| Boards on the windows in a storm, a stretcher | boards, sandbags and rubbish are built and off, until the game has shown them; for a stretcher nothing is measured |
| Effects and sound of the game for *Chaos* | no names of effects or sounds are known |
| Pictures saved by *Photo mode* | a Lua mod cannot save one yet |
| Parachutes, diving, cars in formation | it has to be tried in the game first; the plan for them is in [docs/ROADMAP.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/ROADMAP.md#second-round-air-water-culture-two-lives) |
| The name of a rare weapon version in a mod, the colour of paint | the Lua API needs a function for it |

## Decided: not to be done

| Not planned | Why |
|---|---|
| Anything for online play, aimbots, advantages over other players | VINCØ is for single-player only |
| Selling it, paid extras, early access for money | it is free for everybody who earns no money with it; commercial use needs permission ([the licence in plain words](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE-EXPLAINED.md)) |
| Telemetry without asking, accounts, automatic downloads | the menu goes online only for the update check and for test reports, both only if you want them |
| Control by Twitch or TikTok, AI voice chat | needs the network |
| Replacing the game's phone, own contacts in it | calls start story missions; our apps take its place only while they are open and close when a call comes |
| Choosing missions or chapters | it can break a save |
| A manual gearbox by patching the game | high risk for a small gain |
| Fuel as a mod of its own | the game has fuel already |
| Code from projects whose licence does not allow it | others show us ideas and facts, and we thank them for it ([credits](https://github.com/BattleOnTheRock/VINCO/blob/main/CREDITS.md)); the code is our own |

## How work gets into a release

1. **Built and tested outside the game.** Every push is built and tested by GitHub Actions; every mod has a test of its own.
2. **Tried by script in the game.** Every new function gets an automatic test (*SETTINGS › Release test*). This is the rule since 2026-12-22.
3. **Marked honestly.** New work is called *Testing* or *Lab* until somebody has seen it work.
4. **Confirmed.** A person or a measured value from the game proves it. The [test programme](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/BETA.md) shows how to help.

Since 2026-12-20 the aim is one update a day with three parts: **content** (rows, fixes, documentation), **mod** (work on the Lua mods) and
**planning** (this page and [docs/MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md)).

<details>
<summary><b>Diary of the daily updates</b></summary>

**2026-12-21** – *Content:* fixes from the first in-game test reports, widget looks and opacity, gravity for you or the
world, unique weapon versions, standout vehicles (Lab). *Mod:* Sandbox guns, Threat arrows, Route arrows and World
events reworked. *Planning:* player wishes sorted in [docs/MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md), more about them in
[docs/UNIQUE-HASHES.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/UNIQUE-HASHES.md). In 1.0.0.

**2026-12-21, evening** – *Content:* a key for any menu row, sets of clothes and weapons, tyre sets and stance, blinkers,
grip, teleport to where you look, ocean waves and water level, the *Mod meters* widget, the Studio look. *Mod:* seven new
ones (Needs, Crew, Come back here, Flash to pass, Collector, City jobs, Chaos), rivals in Street race, more orders for the pet
dog. *Planning:* the comparison with other menus in [docs/MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md) is worked off except for its
large and risky entries. All untested, in 1.0.0.

**2026-12-21, night** – *Content:* 132 more vehicle versions (Lab). *Mod:* Courier jobs, Taxi fares, Police duty, Partner,
Sleep, Bounty and Speed records extended; every mod tidies up after itself. *Planning:* all outside sources checked for
newer versions; open: MinHook 1.3.4 and Lua 5.4.9, after the next test round.

**2026-12-21, late night** – *Content:* a panel for every built-in mod and guides on a card that waits for you. *Mod:* all 25
mods of our own extended (car chases, courier tours, special taxi passengers, a driving partner and more). *Planning:* the
next steps per mod in [docs/MOD-PLANS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MOD-PLANS.md). Untested, in 1.0.0.

**2026-12-22** – *Content:* the studios made anew, a mod library, apps on the phone, new notifications and dialogues, single
body values, German and Spanish, names on the world map. *Mod:* Better Life grew to thirty-six parts, among them Phone apps,
Rides, Backroom, City services, People answer and Conversations. *Planning:* automatic tests in the game are the standard for
every new function from now on. In 1.0.0.

**2026-12-24** – *Content:* the events between the mods as one table in [docs/lua-api.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md). *Mod:* five new single mods
(Air service, Arena, Big jobs, Cases, Harbour jobs) and twelve new parts of Better Life, and nearly all the others extended. Tested outside
the game, not played there yet. *Planning:* what was left out, see [above](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#left-out-of-the-mods-so-far). In 1.0.0.

**2026-12-25** – *Content:* mods that follow your saves, a protection for the save, profiles and an order for the mods, permissions with
reasons, screens of the mods, one design for all widgets, a finer minimap, mods made for other loaders, 20 game layers. *Mod:* five new single mods (City
careers, City hack, Doors, My boat, My plane) and twelve new parts of Better Life, and nearly all the others extended; a short run in the game showed that kept cars and
anchored boats stay. *Planning:* most of [the plan for everyday life and the law](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/ROADMAP.md) is built and waits for the game, see [above](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md#built-since-100-out-with-110).
In 1.1.0.

**Release 1.0.0 (2026-12-24)** – *Content:* widgets for status, wanted level and weapon, a crosshair of the menu's own, the game's HUD
hidden without losing the pause menu. *Mod:* Better Life, a bundle whose parts have their own switches. *Planning:* a roadmap with
criteria that can be checked, this page.

</details>

## Done on the way to 1.0.0

Everything below was the old plan. Each point is ticked with the version that brought it; they are all in releases since 0.9.0.

<details>
<summary><b>P0, P1 and P2: 31 points</b></summary>

### P0 · Quality

- [x] GitHub Actions: every push is built and tested on Windows (0.8.1)
- [x] One set of feature maturity levels for the menu, the docs and the wiki (0.8.1)
- [x] In-game test matrix, generated from the feature specs (0.8.1)
- [x] Regression tests for every confirmed feature (0.8.2: `tests/regression_test.py` keeps every row confirmed in game and every native the menu calls)
- [x] Release gate: a release is built only when tests, specs, docs and the privacy scan pass (0.8.1, first version)
- [x] Structured bug tracker: issue forms for bugs, ideas and Lua mods, labels by area and maturity (0.8.2)

### P0 · Stability

- [x] Central compatibility layer: `menu/compat.h` is the one place that knows the supported game builds (0.8.2)
- [x] Central native validation: the natives the menu calls are listed from the source and checked against the game's table at build time and once in game (0.8.2)
- [x] Better crash diagnosis: `VINCOHook.dll` writes a crash report (module and offset, the native that ran, the last menu row) into the log folder (0.8.2; it never got to write under VODKA, made anew for 1.0.0)
- [x] Runtime matrix (game build × layer: VODKA, other loaders, Linux / Wine) in the wiki, from `specs/runtime.toml` (0.8.2)
- [x] Safe hook lifecycle: a register of every hook, hooks off on unload, leftovers after a plugin reload logged (0.8.2)

### P1 · User interface

- [x] Global feature search: rows, paths, descriptions, choice values and feature ids (0.8.3)
- [x] Favourites and history: pins on Home, Recent keeps 8 rows across starts (0.8.3)
- [x] Uniform tooltips: every row's context panel shows its maturity and, with a spec, what it needs and what happens when it can't run (0.8.3)
- [x] Profiles and configuration import: three settings profiles and `VINCO_Import.ini` (0.8.3)
- [x] Better controller support: the game pad can drive the menu, opt-in (0.8.3; in testing)

### P1 · Features

- [x] Garage management: copy, remove and 10 spots specified with save criteria (0.8.4; 10 spots and remove still need the in-game test)
- [x] Navigation extended: route arrows steadier, taller, in five colours (0.8.1, 0.8.4)
- [x] HUD configuration: every widget in one place (*ME › View*), *Hide all widgets* (0.8.4)
- [x] Research database: `specs/research.toml`, rendered into the wiki (0.8.4)

### P1 · Lua ecosystem

- [x] Lua API documented: reference in the wiki plus an index generated from the source; the build fails when a function is not described (0.8.5)
- [x] Script manager (0.8.5)
- [x] Live reload and debugger: reload on save (opt-in), errors with the Lua stack trace, a log per mod (0.8.5)
- [x] Mod manifests and permissions: `permissions = natives, spawn, cash, files` (0.8.5)
- [x] Better settings pages for mods: sections and sliders (0.8.1, first step)

### P2 · Product maturity

- [x] Documentation platform: the GitHub wiki generated from the source (`tools/build_wiki.py`, 29 pages) and published with `tools/publish_wiki.py` (0.9.0)
- [x] Built-in update check: off by default, reads GitHub's public release list, never downloads (0.9.0)
- [x] Rollback system: settings snapshots with undo, save backups listed, `install-vinco.ps1` with backup and `-Rollback` (0.9.0)
- [x] Diagnostic centre: *SETTINGS › About › Diagnostic centre and rollback* checks build, DLL, natives, hooks, crashes, Lua mods, files and logs (0.9.0)
- [x] Public roadmap (this file, 0.8.1)
- [x] Beta tester programme: beta channel in the menu, pre-releases, a test form, [docs/BETA.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/BETA.md) (0.9.0)

</details>

## Feature specifications

Every feature gets a short specification with clear acceptance criteria (`specs/features.toml`, rendered into the wiki
by `tools/build_wiki.py`):

| Field | Meaning |
|---|---|
| Feature ID | A stable id, e.g. `vehicle.repair` |
| Expected behaviour | What it does |
| Preconditions | What must be true before it runs |
| Success condition | How to see that it worked |
| Failure behaviour | What happens when it cannot run (never a crash) |
| Side effects | What else may change (nothing unwanted) |
| Risk | normal, or risky (can change the rest of the playthrough) |
| Supported builds | The game builds it was made and tested for |

Features that change the save get extra criteria: what is written into the save, whether it survives a reload, and how
to undo it.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
