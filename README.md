<div align="center">

![VINCØ – a ViceHook inspired Modmenu](assets/brand/vinco_banner.webp)

# VINCØ
### a ViceHook inspired Modmenu for GTA VI

![Game build](https://img.shields.io/badge/GTA%20VI-1.0.2.1%20(Xbox%20Scarlett)-8a2be2)
![Layer](https://img.shields.io/badge/tested%20on-CNF--Larp-2ea44f)
![Licence](https://img.shields.io/badge/licence-MIT-blue)
![Price](https://img.shields.io/badge/price-free%2C%20no%20sale-red)
![Mode](https://img.shields.io/badge/single--player-only-lightgrey)

</div>

**VINCØ** is a free mouse-and-keyboard mod menu for GTA VI story mode. It started from the open-source
[ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich and brings together what is scattered across many
menus and research projects: a Control Centre with 11 groups and 262 fixed rows (plus the library pages), model
libraries with pictures, a clothing catalogue of 4,831 items, workshops for weapons and vehicles, a discovery
logger, Lua mods and a native console. Each row's description says what the row does; experimental rows also name
the native or game function they use and where that knowledge comes from.

> [!IMPORTANT]
> **VINCØ is an independent project.** It is inspired by and built on the open-source ViceHook, but it is **not
> made, maintained or supported by ViceHook or its author**. Please send VINCØ bugs, questions and wishes **only to
> [this repository's issues](https://github.com/BattleOnTheRock/VINCO/issues)** and never to ViceHook or Ethan Aldrich: they cannot help with VINCØ and
> should not be bothered with it.

> [!NOTE]
> **Single-player only. Use at your own risk. Back up your saves.**
> VINCØ is a non-commercial fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two
> Interactive and contains no game code or game files. It is free: **please never pay for it**
> (see [Licence and legal](#licence-and-legal)).

## Contents

- [At a glance](#at-a-glance)
- [Gallery](#gallery)
- [Compatibility](#compatibility)
- [Quick start](#quick-start)
- [Controls](#controls)
- [Using the menu](#using-the-menu)
- [All features](#all-features)
- [Labs and risky rows](#labs-and-risky-rows)
- [Known issues and work in progress](#known-issues-and-work-in-progress)
- [How VINCØ was made](#how-vinc%C3%B8-was-made)
- [Picture and name library](#picture-and-name-library)
- [Sources, licences and checksums](#sources-licences-and-checksums)
- [Privacy and safety](#privacy-and-safety)
- [Logs and troubleshooting](#logs-and-troubleshooting)
- [Building by hand and tests](#building-by-hand-and-tests)
- [Special thanks](#special-thanks)
- [Forks and redistribution](#forks-and-redistribution)
- [Security](#security)
- [Licence and legal](#licence-and-legal)

## At a glance

| | |
|---|---|
| **Player** | god mode and vitals, zero damage, no ragdoll, unlimited stamina, fast run (the game's own speed multiplier), super jump, shockwave, become any ped you aim at, character replacer |
| **Police and story** | wanted level control and freeze, six-star wanted level, mission timer freeze, story and relationship tools |
| **Money** | cash into the wallet and the bank through the game's own inventory functions and box limits |
| **Arsenal** | 117 weapons the game's own way, weapon sets, weapon library, weapon workshop with part fitting, impact effects (explosive, incendiary, teleport, delete and force gun) |
| **Garage** | vehicle hangar with classes and pictures, saved cars with their full part list, vehicle workshop, auto-drive, condition and nitrous, My vehicles |
| **Travel** | waypoint teleport that lands on the ground, unlimited named saved positions, the 149 mission start points as landmarks |
| **World** | time and game speed, weather, traffic and population density, story tools |
| **People** | people nearby (commands for single peds or the whole crowd), riot levels and civil war, freeze world AI, up to 20 bodyguards, clothing library with add to wardrobe |
| **Discovery** | NPC, animal and prop libraries, a prop editor, a discovery logger that records new models while you play (now with a prop sweep) |
| **Tools** | entity explorer, signal recorder, native console with name table, Lua mods, plugin reload |
| **System** | display options (freecam, field of view), panel colours, saved settings, second key bindings, Labs switch, changelog, About for bug reports |

## Gallery

Every page of the menu, rendered from the real `ViceMenu.asi` without the game (`tools/render_gallery.py`; the dark
background stands in for the game image). Switches show their default state; the model libraries are filled the way
the Discovery Logger fills them while you play. Click a picture for the full size.

<!-- gallery:start -->
<details open>
<summary><b>HOME</b> – 1 picture</summary>

<table>
<tr><td align="center" width="100%"><a href="docs/gallery/01-01-home-home.webp"><img src="docs/gallery/01-01-home-home.webp" alt="HOME › Home"></a><br><sub>HOME › Home</sub></td></tr>
</table>

</details>

<details>
<summary><b>PLAYER</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/02-01-player-player-vitals.webp"><img src="docs/gallery/02-01-player-player-vitals.webp" alt="PLAYER › Player & Vitals"></a><br><sub>PLAYER › Player & Vitals</sub></td><td align="center" width="50%"><a href="docs/gallery/02-02-player-wanted-police.webp"><img src="docs/gallery/02-02-player-wanted-police.webp" alt="PLAYER › Wanted & Police"></a><br><sub>PLAYER › Wanted & Police</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/02-03-player-cash-banking.webp"><img src="docs/gallery/02-03-player-cash-banking.webp" alt="PLAYER › Cash & Banking"></a><br><sub>PLAYER › Cash & Banking</sub></td><td align="center" width="50%"><a href="docs/gallery/02-04-player-weapons-loadouts.webp"><img src="docs/gallery/02-04-player-weapons-loadouts.webp" alt="PLAYER › Weapons & Loadouts"></a><br><sub>PLAYER › Weapons & Loadouts</sub></td></tr>
</table>

</details>

<details>
<summary><b>ARSENAL</b> – 6 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/03-01-arsenal-give-weapon.webp"><img src="docs/gallery/03-01-arsenal-give-weapon.webp" alt="ARSENAL › Give Weapon"></a><br><sub>ARSENAL › Give Weapon</sub></td><td align="center" width="50%"><a href="docs/gallery/03-02-arsenal-weapon-library.webp"><img src="docs/gallery/03-02-arsenal-weapon-library.webp" alt="ARSENAL › Weapon Library"></a><br><sub>ARSENAL › Weapon Library</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/03-02-arsenal-weapon-library-workspace.webp"><img src="docs/gallery/03-02-arsenal-weapon-library-workspace.webp" alt="ARSENAL › Weapon Library – workspace"></a><br><sub>ARSENAL › Weapon Library – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery/03-03-arsenal-customize-weapon.webp"><img src="docs/gallery/03-03-arsenal-customize-weapon.webp" alt="ARSENAL › Customize Weapon"></a><br><sub>ARSENAL › Customize Weapon</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/03-04-arsenal-weapon-workshop.webp"><img src="docs/gallery/03-04-arsenal-weapon-workshop.webp" alt="ARSENAL › Weapon Workshop"></a><br><sub>ARSENAL › Weapon Workshop</sub></td><td align="center" width="50%"><a href="docs/gallery/03-05-arsenal-give-items.webp"><img src="docs/gallery/03-05-arsenal-give-items.webp" alt="ARSENAL › Give Items"></a><br><sub>ARSENAL › Give Items</sub></td></tr>
</table>

</details>

<details>
<summary><b>GARAGE</b> – 6 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/04-01-garage-vehicle-condition.webp"><img src="docs/gallery/04-01-garage-vehicle-condition.webp" alt="GARAGE › Vehicle Condition"></a><br><sub>GARAGE › Vehicle Condition</sub></td><td align="center" width="50%"><a href="docs/gallery/04-02-garage-driving.webp"><img src="docs/gallery/04-02-garage-driving.webp" alt="GARAGE › Driving"></a><br><sub>GARAGE › Driving</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/04-03-garage-saved-cars.webp"><img src="docs/gallery/04-03-garage-saved-cars.webp" alt="GARAGE › Saved Cars"></a><br><sub>GARAGE › Saved Cars</sub></td><td align="center" width="50%"><a href="docs/gallery/04-04-garage-vehicle-hangar.webp"><img src="docs/gallery/04-04-garage-vehicle-hangar.webp" alt="GARAGE › Vehicle Hangar"></a><br><sub>GARAGE › Vehicle Hangar</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/04-04-garage-vehicle-hangar-workspace.webp"><img src="docs/gallery/04-04-garage-vehicle-hangar-workspace.webp" alt="GARAGE › Vehicle Hangar – workspace"></a><br><sub>GARAGE › Vehicle Hangar – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery/04-05-garage-vehicle-workshop.webp"><img src="docs/gallery/04-05-garage-vehicle-workshop.webp" alt="GARAGE › Vehicle Workshop"></a><br><sub>GARAGE › Vehicle Workshop</sub></td></tr>
</table>

</details>

<details>
<summary><b>TRAVEL</b> – 3 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/05-01-travel-teleport-places.webp"><img src="docs/gallery/05-01-travel-teleport-places.webp" alt="TRAVEL › Teleport & Places"></a><br><sub>TRAVEL › Teleport & Places</sub></td><td align="center" width="50%"><a href="docs/gallery/05-02-travel-saved-positions.webp"><img src="docs/gallery/05-02-travel-saved-positions.webp" alt="TRAVEL › Saved Positions"></a><br><sub>TRAVEL › Saved Positions</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/05-03-travel-landmarks.webp"><img src="docs/gallery/05-03-travel-landmarks.webp" alt="TRAVEL › Landmarks"></a><br><sub>TRAVEL › Landmarks</sub></td></tr>
</table>

</details>

<details>
<summary><b>WORLD</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/06-01-world-time.webp"><img src="docs/gallery/06-01-world-time.webp" alt="WORLD › Time"></a><br><sub>WORLD › Time</sub></td><td align="center" width="50%"><a href="docs/gallery/06-02-world-weather.webp"><img src="docs/gallery/06-02-world-weather.webp" alt="WORLD › Weather"></a><br><sub>WORLD › Weather</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/06-03-world-world-traffic.webp"><img src="docs/gallery/06-03-world-world-traffic.webp" alt="WORLD › World & Traffic"></a><br><sub>WORLD › World & Traffic</sub></td><td align="center" width="50%"><a href="docs/gallery/06-04-world-story.webp"><img src="docs/gallery/06-04-world-story.webp" alt="WORLD › Story"></a><br><sub>WORLD › Story</sub></td></tr>
</table>

</details>

<details>
<summary><b>PEOPLE</b> – 4 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/07-01-people-people-nearby.webp"><img src="docs/gallery/07-01-people-people-nearby.webp" alt="PEOPLE › People Nearby"></a><br><sub>PEOPLE › People Nearby</sub></td><td align="center" width="50%"><a href="docs/gallery/07-02-people-bodyguards.webp"><img src="docs/gallery/07-02-people-bodyguards.webp" alt="PEOPLE › Bodyguards"></a><br><sub>PEOPLE › Bodyguards</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/07-03-people-clothing-library.webp"><img src="docs/gallery/07-03-people-clothing-library.webp" alt="PEOPLE › Clothing Library"></a><br><sub>PEOPLE › Clothing Library</sub></td><td align="center" width="50%"><a href="docs/gallery/07-03-people-clothing-library-workspace.webp"><img src="docs/gallery/07-03-people-clothing-library-workspace.webp" alt="PEOPLE › Clothing Library – workspace"></a><br><sub>PEOPLE › Clothing Library – workspace</sub></td></tr>
</table>

</details>

<details>
<summary><b>DISCOVERY</b> – 9 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/08-01-discovery-npcs.webp"><img src="docs/gallery/08-01-discovery-npcs.webp" alt="DISCOVERY › NPCs"></a><br><sub>DISCOVERY › NPCs</sub></td><td align="center" width="50%"><a href="docs/gallery/08-01-discovery-npcs-workspace.webp"><img src="docs/gallery/08-01-discovery-npcs-workspace.webp" alt="DISCOVERY › NPCs – workspace"></a><br><sub>DISCOVERY › NPCs – workspace</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/08-02-discovery-animals.webp"><img src="docs/gallery/08-02-discovery-animals.webp" alt="DISCOVERY › Animals"></a><br><sub>DISCOVERY › Animals</sub></td><td align="center" width="50%"><a href="docs/gallery/08-02-discovery-animals-workspace.webp"><img src="docs/gallery/08-02-discovery-animals-workspace.webp" alt="DISCOVERY › Animals – workspace"></a><br><sub>DISCOVERY › Animals – workspace</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/08-03-discovery-props.webp"><img src="docs/gallery/08-03-discovery-props.webp" alt="DISCOVERY › Props"></a><br><sub>DISCOVERY › Props</sub></td><td align="center" width="50%"><a href="docs/gallery/08-03-discovery-props-workspace.webp"><img src="docs/gallery/08-03-discovery-props-workspace.webp" alt="DISCOVERY › Props – workspace"></a><br><sub>DISCOVERY › Props – workspace</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/08-04-discovery-prop-editor.webp"><img src="docs/gallery/08-04-discovery-prop-editor.webp" alt="DISCOVERY › Prop Editor"></a><br><sub>DISCOVERY › Prop Editor</sub></td><td align="center" width="50%"><a href="docs/gallery/08-05-discovery-candidates.webp"><img src="docs/gallery/08-05-discovery-candidates.webp" alt="DISCOVERY › Candidates"></a><br><sub>DISCOVERY › Candidates</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/08-05-discovery-candidates-workspace.webp"><img src="docs/gallery/08-05-discovery-candidates-workspace.webp" alt="DISCOVERY › Candidates – workspace"></a><br><sub>DISCOVERY › Candidates – workspace</sub></td></tr>
</table>

</details>

<details>
<summary><b>TOOLS</b> – 7 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/09-01-tools-explorer.webp"><img src="docs/gallery/09-01-tools-explorer.webp" alt="TOOLS › Explorer"></a><br><sub>TOOLS › Explorer</sub></td><td align="center" width="50%"><a href="docs/gallery/09-02-tools-signal-recorder.webp"><img src="docs/gallery/09-02-tools-signal-recorder.webp" alt="TOOLS › Signal Recorder"></a><br><sub>TOOLS › Signal Recorder</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/09-02-tools-signal-recorder-workspace.webp"><img src="docs/gallery/09-02-tools-signal-recorder-workspace.webp" alt="TOOLS › Signal Recorder – workspace"></a><br><sub>TOOLS › Signal Recorder – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery/09-03-tools-logger.webp"><img src="docs/gallery/09-03-tools-logger.webp" alt="TOOLS › Logger"></a><br><sub>TOOLS › Logger</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/09-03-tools-logger-workspace.webp"><img src="docs/gallery/09-03-tools-logger-workspace.webp" alt="TOOLS › Logger – workspace"></a><br><sub>TOOLS › Logger – workspace</sub></td><td align="center" width="50%"><a href="docs/gallery/09-04-tools-lua-mods.webp"><img src="docs/gallery/09-04-tools-lua-mods.webp" alt="TOOLS › Lua Mods"></a><br><sub>TOOLS › Lua Mods</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/09-05-tools-mod-page.webp"><img src="docs/gallery/09-05-tools-mod-page.webp" alt="TOOLS › Mod Page"></a><br><sub>TOOLS › Mod Page</sub></td></tr>
</table>

</details>

<details>
<summary><b>SYSTEM</b> – 5 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/10-01-system-display.webp"><img src="docs/gallery/10-01-system-display.webp" alt="SYSTEM › Display"></a><br><sub>SYSTEM › Display</sub></td><td align="center" width="50%"><a href="docs/gallery/10-02-system-settings.webp"><img src="docs/gallery/10-02-system-settings.webp" alt="SYSTEM › Settings"></a><br><sub>SYSTEM › Settings</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/10-03-system-menu-keys.webp"><img src="docs/gallery/10-03-system-menu-keys.webp" alt="SYSTEM › Menu Keys"></a><br><sub>SYSTEM › Menu Keys</sub></td><td align="center" width="50%"><a href="docs/gallery/10-04-system-labs.webp"><img src="docs/gallery/10-04-system-labs.webp" alt="SYSTEM › Labs"></a><br><sub>SYSTEM › Labs</sub></td></tr>
<tr><td align="center" width="50%"><a href="docs/gallery/10-05-system-about.webp"><img src="docs/gallery/10-05-system-about.webp" alt="SYSTEM › About"></a><br><sub>SYSTEM › About</sub></td></tr>
</table>

</details>

<details>
<summary><b>CREDITS</b> – 2 pictures</summary>

<table>
<tr><td align="center" width="50%"><a href="docs/gallery/11-01-credits-credits-legal.webp"><img src="docs/gallery/11-01-credits-credits-legal.webp" alt="CREDITS › Credits & Legal"></a><br><sub>CREDITS › Credits & Legal</sub></td><td align="center" width="50%"><a href="docs/gallery/11-02-credits-special-thanks.webp"><img src="docs/gallery/11-02-credits-special-thanks.webp" alt="CREDITS › Special Thanks"></a><br><sub>CREDITS › Special Thanks</sub></td></tr>
</table>

</details>
<!-- gallery:end -->

## Compatibility

| | |
|---|---|
| Game | GTA VI, Xbox Series ("Scarlett") build **1.0.2.1** (`game_scarlett_master.exe`, PE timestamp **1794606036**) |
| Other builds | not supported: natives are bound by id, and rows that use game addresses check the code bytes first and refuse on any other build |
| Mode | offline story mode only; nothing here touches online play |
| Input | mouse and keyboard; the menu cannot be driven with a game pad. On layers with SDL 3 (Larp), ViceHook hands the pads the layer reads on to plugins and Lua mods |

### Compatibility layers

VINCØ is a plugin. It runs inside a compatibility layer that starts the game on PC. ViceHook finds the game image
by its debug record (`game_scarlett_master.pdb`), whatever the layer calls the module.

| Layer | Mods folder | Status |
|---|---|---|
| **CNF-Larp** | `mods` beside `larp.exe` | **tested**: VINCØ is developed and tested on it |
| larpcity/larp and other Larp forks (repository blocked on GitHub since 2026-12-15) | `mods` beside `larp.exe` | expected to work, not tested |
| VODKA (built on Larp) | the launcher's `mods` folder | **partly confirmed**: a user's log with VINCØ 0.3.4 ([issue #1](https://github.com/BattleOnTheRock/VINCO/issues/1)) shows it loads and runs (game build found, menu, overlay, pad and balances work); further tests are in progress |
| VIctory | `%LOCALAPPDATA%\victory\mods` | ViceHook itself is tested there by its author; VINCØ is not tested |
| darner, foxhound and other VIctory forks | the layer's own `mods` folder | not tested |

If you run VINCØ on another layer, please [open an issue](https://github.com/BattleOnTheRock/VINCO/issues) with the result and the first lines of
`ViceLogs\ViceHook_<date>_<time>.log`.

## Quick start

### Option A: prebuilt download

1. Open [Releases](https://github.com/BattleOnTheRock/VINCO/releases/latest) and download `VINCO-<version>-win64.zip`.
2. Optional: check it against `SHA256SUMS.txt` from the same release
   (PowerShell: `Get-FileHash .\VINCO-<version>-win64.zip`).
3. Unzip it and copy everything in its `mods` folder into your layer's mods folder (see the table above).
4. Start the game and press **F4**.

The zip holds the same files the build script makes: `ViceHook.dll`, `ViceMenu.asi`, the picture and name library,
the logo and the licence files. Get it only from this repository's Releases page.

### Option B: build it yourself

One script does everything.

1. Download or clone this repository, for example to `C:\Mods\VINCO`.
2. Double-click **`SETUP-AND-BUILD.bat`**. It
   - checks Windows, free disk space and the repository folders;
   - looks for Git, CMake and Visual Studio 2022 or newer (or the Build Tools) with the C++ workload, and Python 3
     (optional, only for the Python tests);
   - offers to install anything missing with `winget` (it asks first; nothing is installed without your *Y*);
   - builds the mod and runs the tests;
   - copies the finished files, the picture library included, into **`mods\`** inside the repository folder.
3. Copy everything in the repository's `mods\` folder into your layer's mods folder (see the table above).
4. Start the game and press **F4**.

`SETUP-AND-BUILD.bat /check` only checks the PC and lists what is missing, without installing or building.
To update later: download the new release (option A), or pull the repository and run `SETUP-AND-BUILD.bat` again
(option B). Your settings (`ViceMenu_*.ini`) and the libraries the Discovery Logger filled stay as they are.

To uninstall, delete `ViceHook.dll`, `ViceMenu.asi`, `VINCO_Logo.png`, the `ViceHook_*.tsv` files, the `VINCO-*`
licence files and the `thumbs` folder from the mods folder (and `ViceLogs` and the `ViceMenu_*.ini` settings if you
like). File names keep their
ViceHook names, so existing guides and plugins keep working.

## Controls

| Key | Mouse | |
|---|---|---|
| **F4** | | open / close the menu (closing gives the game its mouse and keyboard back); a second key of your choice: *SYSTEM › Menu Keys › Open / close menu* |
| | click | choose a group, page or row; click a switch to toggle it |
| | wheel, scroll bar | scroll lists |
| Num 8 / Num 2 | | move |
| Num 4 / Num 6 | value arrows | change a value |
| Num 5 | | select / run |
| Num 0 / Esc | | back |
| Page Up / Page Down | | previous / next group |
| Num 7 / Num 9 | | previous / next page inside a group |
| Num . | | secondary action of a row (where a row has one) |
| Num * | | workspaces (launcher) |
| Num / | | search all rows |
| `` ` `` (left of 1) | | native console |
| Insert | | reload all plugins |

**No numpad?** Every menu key has a second key: by default the arrow keys move and change values, Enter selects
and Backspace goes back. All of them can be changed on *SYSTEM › Menu Keys*. With the numpad keys, keep NumLock on.

## Using the menu

- **Where it works:** anywhere in story mode – on foot, in a vehicle, during missions and in the game's **pause
  menu**. When the game's frame counter stops (pause menu), ViceHook keeps the menu running on the wall clock, so
  you can change settings while the game is paused.
- **The game keeps running** while the menu is open: opening it does not pause the game. The menu takes the mouse
  and keyboard while it is open (no mouse look, no game keys); **F4** closes it and gives both back.
- **Layout:** groups on the left, the page's rows in the middle, and on the right the inspector with the row's
  description, its state and chips for LAB, RISKY and a confirm step.
- **Labs:** experimental rows are locked until *SYSTEM › Labs › Experimental features* is ON
  (see [Labs and risky rows](#labs-and-risky-rows)).
- **Settings are kept:** *SYSTEM › Settings › Save current settings* stores every switch and choice; panel colours
  and *Keep Labs and spawning unlocked* are saved at once. The files (`ViceMenu_*.ini`) sit beside the menu.
- **Lua mods** can add their own pages and hotkeys; their hotkeys work while the menu is closed.

## All features

Every row of the menu, generated from the source (`tools/list_features.py`, also in
[docs/FEATURES.md](docs/FEATURES.md)). **Lab** = experimental, locked until Labs is on; **risky** = can change the
rest of the playthrough (confirmation dialog); **confirmed** = the row records an in-game confirmation. Click a
group to open it.

<details>
<summary><b>HOME</b> – pages built at run time</summary>

**Control Centre**

- Built at run time (catalogue, list or text page): see the menu.

</details>

<details>
<summary><b>PLAYER</b> – 77 rows</summary>

**Player & Vitals**

- God mode
- Heal and restore vitals
- Revive from downed — *Lab*
- Revive player (only when dead) — *Lab*
- Fill body armour now — *confirmed*
- Infinite body armour — *confirmed*
- Zero damage (all 19 damage types) — *Lab*
- Full damage proofs — *Lab*
- No ragdoll
- Unlimited stamina
- Infinite underwater breath — *confirmed*
- Clean player (blood, dirt, wet, sweat) — *confirmed*
- Fast run
- Run speed
- Run indoors (apartments) — *confirmed*
- Super jump
- Launch up
- Shockwave now — *confirmed*
- Stomp on landing — *confirmed*
- Shockwave radius
- Shockwave strength
- Silent footsteps — *Lab*
- Invisible
- Freeze in place
- Bring the other character here
- Become the person you aim at — *risky*
- Hulk form (Kyle's monster) — *risky, Lab*
- Hulk form: undo
- Block the phone while borrowed
- Return on arrest or death
- Use the game's own switch flags — *Lab*
- Back to my character
- Character replacer: Jason — *risky, Lab*
- Character replacer: Lucia — *risky, Lab*
- Character height
- Infinite focus — *confirmed*
- Focus slot
- Focus meter: read — *Lab*
- Emote
- Play emote — *confirmed*
- Stop emote
- Body shape: check
- Body fat — *confirmed*
- Body muscle — *confirmed*
- Body shape: back to own

**Wanted & Police**

- Never wanted
- Clear wanted level
- Wanted level to set
- Set wanted level
- Allow six stars — *confirmed*
- Lock wanted level — *Lab*
- Police ignore you
- No random police
- Police dispatch off — *Lab*
- No crime reports — *Lab*
- Everyone ignores you
- Animals ignore me (hunting) — *Lab*
- Calm bystanders (no shocking events) — *confirmed*

**Cash & Banking**

- Cash amount
- Add cash to wallet (game inventory)
- Read cash, bank and stash
- Read wallet balance
- Set ped money field (max $65,535, not the wallet)
- Bank amount
- Deposit to bank — *confirmed*

**Weapons & Loadouts**

- Weapon set
- Give selected weapon set
- Infinite ammo (no reload)
- Infinite reserve ammo — *confirmed*
- Explosive bullets (aimed target)
- Explosive ammo cheat (game's own) — *confirmed*
- Fire ammo cheat (game's own) — *confirmed*
- Impact effect — *confirmed*
- One-shot kills (aimed target)
- Weapon damage — *Lab*
- Weapon damage (alt native) — *Lab*
- NPC melee damage — *Lab*

</details>

<details>
<summary><b>ARSENAL</b> – 1 row, plus pages built at run time</summary>

**Give Weapon (game method)**

- Built at run time (catalogue, list or text page): see the menu.

**Weapon Library**

- Select a weapon to inspect or equip if already owned

**Customize Weapon**

- Built at run time (catalogue, list or text page): see the menu.

**Weapon Workshop**

- Built at run time (catalogue, list or text page): see the menu.

**Give Items**

- Built at run time (catalogue, list or text page): see the menu.

</details>

<details>
<summary><b>GARAGE</b> – 58 rows, plus pages built at run time</summary>

**Vehicle Condition**

- Repair and clean
- Fix tyres
- Flip upright
- Auto repair
- Indestructible
- Seatbelt (never fall off)
- No explosion on contact — *Lab*
- Reinforced vehicle — *Lab*
- Survives heavy explosions — *Lab, known gap*
- No homing-missile lock-on — *Lab*
- Invisible vehicle
- Show current vehicle model ID
- Explode

**Driving**

- Left click does not accelerate
- Engine power
- Speed boost
- Top speed — *Lab*
- Jump
- Stop
- Engine on
- Kill engine (stays off) — *confirmed*
- No gravity — *confirmed*
- Show fuel and nitrous
- Infinite fuel (tank never drops) — *Lab, confirmed*
- Keep the tank full (refill) — *confirmed*
- Nitrous capacity — *confirmed*
- Infinite nitro (needs a nitro kit) — *confirmed*
- Auto-drive to the waypoint — *confirmed*
- Auto-drive: cruise around — *Lab*
- Auto-drive style — *confirmed*
- Auto-drive speed — *confirmed*
- Stop auto-drive
- Clean this vehicle — *confirmed*
- Register as personal vehicle
- My vehicle
- Spawn selected vehicle
- Add the vehicle I sit in
- Remove selected from the list
- Auto-add my vehicles — *Lab*
- All garages: 10 spots — *risky, Lab*
- Garage: car
- Garage: garage
- Garage: copy the car into a free spot — *risky, confirmed*
- Garage: remove the copy — *risky, Lab*
- Garage: list garages and cars — *confirmed*
- Hotwire and unlock this vehicle — *confirmed*
- Upgrade — *confirmed*
- Install upgrade — *confirmed*
- Interior colour — *Lab*
- Open all doors
- Close all doors
- Lock doors
- Unlock doors
- Lights on
- Lights normal
- Radio: choose station / off
- Radio: skip forward — *Lab*

**Saved Cars**

- Built at run time (catalogue, list or text page): see the menu.

**Vehicle Hangar**

- Open the vehicle model catalogue

**Vehicle Workshop**

- Built at run time (catalogue, list or text page): see the menu.

</details>

<details>
<summary><b>TRAVEL</b> – 16 rows, plus pages built at run time</summary>

**Teleport & Places**

- Undo last teleport
- Place
- Go to place
- To map waypoint
- Into the nearest vehicle
- To the other character
- Forward 5 m
- Up 5 m
- Down 5 m
- Ground teleport distance — *confirmed*
- Teleport forward onto the ground — *confirmed*
- No-clip (W/S, Space/Ctrl, Shift)
- Interior here: read id — *Lab*
- Interior sets: scan here — *Lab*
- Interior set — *Lab*
- Interior set: switch on/off — *risky, Lab*

**Saved Positions**

- Built at run time (catalogue, list or text page): see the menu.

**Landmarks**

- Built at run time (catalogue, list or text page): see the menu.

</details>

<details>
<summary><b>WORLD</b> – 45 rows</summary>

**Time**

- Hour +1
- Hour -1
- Morning (07:00)
- Noon (12:00)
- Evening (19:00)
- Midnight (00:00)
- Freeze clock
- Follow PC clock
- Game speed

**Weather**

- Weather
- Apply
- Keep this weather
- Back to normal weather
- Fix game weather — *Lab*
- Season — *Lab*
- Let go of stuck weather — *Lab*
- Timed weather ends properly — *Lab*
- Weather fix: show status — *Lab*
- Rain
- Wind speed
- Snow — *Lab*
- Game weather list
- Apply listed weather
- Lightning flash
- Lightning strike (where I look) — *confirmed*

**World & Traffic**

- Traffic
- Pedestrians
- No random trains
- No random boats
- Pedestrians flee
- Gravity
- Clear the area (50 m)
- Explosion ahead
- Show the whole map (fog hidden)
- Reveal the whole map — *confirmed*

**Story & Relationships**

- Relationship target
- Set relationship once — *confirmed*
- Jason target
- Set Jason criminal status once — *confirmed*
- Lucia target
- Set Lucia criminal status once — *confirmed*
- Refresh current status
- Hold both criminal statuses at the targets — *risky, confirmed*
- Freeze mission timers — *risky, Lab*
- Force mission fail — *risky, Lab*

</details>

<details>
<summary><b>PEOPLE</b> – 1 row, plus pages built at run time</summary>

**People Nearby**

- Built at run time (catalogue, list or text page): see the menu.

**Bodyguards**

- Built at run time (catalogue, list or text page): see the menu.

**Clothing Library**

- Select a clothing item to inspect it

</details>

<details>
<summary><b>DISCOVERY</b> – 4 rows, plus pages built at run time</summary>

**NPC Library**

- Open the NPC model catalogue

**Animal Library**

- Open the animal model catalogue

**Prop Library**

- Open the prop model catalogue

**Prop Editor**

- Built at run time (catalogue, list or text page): see the menu.

**Discovery Candidates**

- Review discovered models before library import

</details>

<details>
<summary><b>TOOLS</b> – 43 rows, plus pages built at run time</summary>

**Explorer**

- Read the game's weather list
- Read entity pools
- Read weather & world state
- Snow experiment: candidate
- Snow experiment: value
- Try snow candidate — *Lab*
- Reload ViceHook_NameGuesses.txt
- Trace what the game calls: System > Signals

**Signal Recorder**

- Recording
- Source: native tracer
- Source: discovery scans
- Source: entity events
- Source: menu actions
- Source: faults and rejects
- Trace target
- Type custom pattern
- Start native trace
- Count duration
- Count every native
- Stop trace / count
- Clear live view
- Write log now

**Discovery Logger**

- Background Discovery Logger
- Scan interval
- Scan now (requires logger ON)
- Raw native diagnostics
- Run nearby-native layout probe
- Nearby buffer layout
- Separate animals (IS_PED_HUMAN)
- Read model traits (sex, seats)
- Max. plausible distance
- Repeated after
- Validated after
- Validated needs
- Prop sweep (find props without aiming) — *Lab, confirmed*
- Full object-pool scan unavailable: no verified object iterator (the sweep above covers what the rays hit)
- Refresh model libraries
- Reload model-name dictionary
- Reload thumbnail index
- Flush catalogue to disk
- Show discovery statistics
- Show catalogue folder
- Prop Library: add the dictionary's props

**Mods**

- Built at run time (catalogue, list or text page): see the menu.

**Lua**

- Built at run time (catalogue, list or text page): see the menu.

</details>

<details>
<summary><b>SYSTEM</b> – 30 rows, plus pages built at run time</summary>

**Display**

- Show position
- Speedometer
- Log position
- First-person view — *confirmed*
- Freecam — *Lab*
- Ghost observer — *Lab*
- Wide field of view — *Lab*
- Stop camera shake
- Vision filter — *Lab*
- Night vision — *Lab*
- Clear screen effects

**Settings**

- Panel colours
- Panel style
- Mini bar: keep playing while it is open
- Keep Labs and spawning unlocked
- Save current settings
- Load saved settings now
- Forget saved settings
- Reset all values
- Enable experimental library spawning
- Spawn a copy of my vehicle
- List my spawned entities
- Delete my spawned entities — *Lab*
- Reload model-name dictionary
- Refresh all libraries
- Reset library search

**Menu Keys**

- Built at run time (catalogue, list or text page): see the menu.

**Labs**

- Experimental features
- Research: friendly factions, damage proofs, police dispatch
- Research: unlimited focus (now Player > Infinite focus) — *Lab*
- Blocked: cutscene skip, clothing, bank balance

**About**

- Built at run time (catalogue, list or text page): see the menu.

</details>

<details>
<summary><b>CREDITS</b> – pages built at run time</summary>

**Credits & Legal**

- Built at run time (catalogue, list or text page): see the menu.

**Special Thanks**

- Built at run time (catalogue, list or text page): see the menu.

</details>


The menu's own changelog is on *SYSTEM › Settings › Changelog* and in [CHANGELOG.md](CHANGELOG.md).

## Labs and risky rows

Rows marked **[Lab]** are experiments. They stay locked until *SYSTEM › Labs › Experimental features* is ON. Many of
them have not been confirmed in game yet; the description says what each row calls and what is known.

Rows that can change the rest of your playthrough are marked **risky**: money (wallet and bank), story status and
relationships, mission timers and mission fail, map reveal, interior sets, becoming another ped and the character
replacer, registering a personal vehicle, fitting parts without the kit check, Freeze world AI and the garage
experiment. A risky row has a red line under it, a red box in the inspector and a confirmation dialog. **Back up your save before you try them.** The garage experiment backs up the
save folder by itself before it writes.

## Known issues and work in progress

**Known not to work**

| Row or idea | State |
|---|---|
| Weapon damage multiplier | no effect in game; a second Lab row tries another native, its effect is unknown |
| Radio station select | removed: no working native found |
| Snow [Lab] | the game's own snow switch is set, but build 1.0.2.1 draws hail instead of snow |
| Character height | no native known; shown as unavailable |

**Work in progress**

| Item | State |
|---|---|
| Garage expander (more cars than spots) | works in Labs since 2026-12-17: a chosen garage becomes a 3-spot one, and a chosen car is copied into it; kept after saving and loading ([docs/GARAGE-RESEARCH.md](docs/GARAGE-RESEARCH.md)) |
| Auto-rob and auto-sell vehicles | planned; needs a native trace of a robbery and a sale done by hand |
| Bone aim | planned, not started |
| Update check | planned: an optional check for a new release once per game start (prebuilt releases with checksums are available) |
| Other compatibility layers | only CNF-Larp is tested; VODKA is partly confirmed by a user's log, further tests are in progress |
| Bug tracker | planned: a list of known bugs and their state, kept up to date in this repository |
| Minimal second design | built 2026-12-16: *Settings › Panel style › Mini bar (left)*, a small bar with 48 functions in six tabs; optional, the full screen stays the default; both designs switch at once while the menu is open |
| Online lock | planned (fair play): a module that blocks every menu function as soon as the game is in an online session |

**Not yet confirmed in game** (rows that work in theory and need testers): top speed with engine power, the reworked riot
and Civil war, Prop sweep, the garage experiment, Freeze mission timers, Freeze world AI, the character replacer and
Survives heavy explosions (the first version had no effect; reworked). Overall 45 rows are Lab rows and 43 rows record an
in-game confirmation; [docs/FEATURES.md](docs/FEATURES.md) shows the state of each row. Reports with the log lines are very welcome.

## How VINCØ was made

**The base.** VINCØ started from [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich, used under its
MIT licence: a working copy from the 0.3 line (the closest tagged release is
[`v0.3.2`](https://github.com/0x000NULL/vicehook/tree/v0.3.2), `10d4c35f53aa0e273ed12e2139699e6cd7b00ed9`; this
repository calls its base 0.3.4). ViceHook is a separate project; its author has no part in VINCØ. ViceHook is a C++
DLL (`ViceHook.dll`) that hooks the game's script virtual machine, calls the game's natives by their 64-bit handler
ids, loads `.asi` plugins, draws an overlay and offers a native console and tracer. VINCØ's menu is one of those
plugins (`ViceMenu.asi`). Later ViceHook parts were ported in: the native fault cutoff (0.4.0), and give weapon, the
vehicle part list, landmarks, the Lua mod host and SDL3 pads (0.7.0 to 0.9.0).

**Natives.** Names, ids and argument types come from the GTA VI NativeDB of ScriptHook VI (CC BY 4.0, included
unchanged). Rows call natives only with the argument types the NativeDB documents. Where a native's meaning is
unclear or disputed, the row says so and stays in Labs. If a native faults three times in a row, ViceHook stops calling it for
the rest of the session.

**Game functions by address.** A few rows need the game's own functions that no native exposes (wallet and bank,
part fitting, waypoint address, the garage experiment). They run on build 1.0.2.1 only, and only after the first
bytes of each function have been compared with that build; on any difference nothing is called. All calls are
wrapped in structured exception handling.

**Research.** Every method was checked against public research before it went in: other menus and SDKs of the same
build, native research databases and game-written saves. Each source is credited below with what exactly was taken.
Nothing was copied from projects whose licence does not allow it; where only a method or a fact was learned, that
is said too.

**Testing.** Every build runs 11 C++ test suites (CTest) and 4 Python contract tests: menu structure, settings,
spawn paths, the discovery pipeline, the picture atlas, the garage plan and more. New rows that use unconfirmed
natives or game functions start in Labs and leave it only after a check in game; that check is written into the
row's description.

**AI assistance.** The code was written with the help of an AI coding assistant (Claude Code). Every change was built
and tested before it went in.

## Picture and name library

The libraries show model names and pictures from a ready-made library that **comes with this repository** (about
300 MB of picture pages). The build installs it beside the menu, so you get names and pictures out of the box. The
SHA-256 of every library file is in [LIBRARY-SHA256SUMS.txt](LIBRARY-SHA256SUMS.txt).

| File | What it gives | Rebuilt by |
|---|---|---|
| `ViceHook_ModelNames.tsv` | names and classes for vehicles, peds, animals and props | `tools/names_from_reference_docs.py` |
| `ViceHook_Clothing.tsv` | the Clothing Library list | `tools/build_clothing_catalog.py` |
| `ViceHook_Workshop.tsv` | the part lists of the Weapon and Vehicle Workshops | `tools/build_workshop_data.py` |
| `ViceHook_Thumbs.tsv` + `thumbs\` | thumbnail atlas: 325 vehicles, 256 animals, 1,839 peds, 13,532 props, 70 weapons and 4,709 clothing items | `tools/build_thumb_atlas.py` (needs Pillow) |

The menu works without these files, but then shows no names, pictures or workshop parts. Rebuilding the pictures
needs the crawler caches they were taken from, which are not part of this repository
([docs/DISCOVERY-LOGGER.md](docs/DISCOVERY-LOGGER.md)). Where the names and pictures come from is listed in the next
section and in [NOTICE.md](NOTICE.md).

## Sources, licences and checksums

Checked on 2026-12-14. *Commit* is the state that was read or included (for included files, the exact source
state; otherwise the state checked last). *SHA-256* is given for every file that ships in this repository.

### Included in this repository

| Source | Licence | Version / commit | What VINCØ includes | SHA-256 of the included file |
|---|---|---|---|---|
| [ViceHook](https://github.com/0x000NULL/vicehook) – Ethan Aldrich (independent; not involved in VINCØ) | MIT | base from the 0.3 line (closest tag `v0.3.2` `10d4c35f53aa0e273ed12e2139699e6cd7b00ed9`); ported from [`v0.9.0`](https://github.com/0x000NULL/vicehook/tree/v0.9.0) `c4f35328796b0b5119c0e2b1412a7839b10870fe`; checked up to `c7bfc9596aec1202cd55a93a6403b3521b374acf`; methods from [`v0.16.0`](https://github.com/0x000NULL/vicehook/tree/v0.16.0) `b0992801087c635fb814ad86db1603e0095e791e` (added 2026-12-18: the 30 s native rescan, the dry-ground search after a teleport) | the hook, loader, overlay, console, tracer, SDK and menu base; fault cutoff, give weapon, vehicle part list, landmarks, Lua host, SDL3 pads | `LICENSE` `9e8d8a269b27678d68d53ad7bc4289829d007ada86c7d6bd1e9b8234d0905013` |
| ScriptHook VI NativeDB – modpapi (the repository `github.com/modpapi/scripthook-vi` is no longer available, 404 on 2026-12-18; the included copy is unchanged) | NativeDB: CC BY 4.0 (the rest of that repository is GPL-3.0; none of it is used) | release v0.6.0, `013488cf5df54dd37fa4eea86fb6bb32750ad223` | `nativedb/db/1794606036/native_table_full.json`, unchanged, as `data/natives-1794606036.json`; `natives.h`, `native_table.inc` and `luanatives.h` are generated from it | `data/natives-1794606036.json` `d39da56e9d8fc8e50b5799d1bf8130b9c81d79a2a9a03be53afb0f5cf0cbbd88` (identical to the upstream file); `data/LICENSE-nativedb` `9ba9550ad48438d0836ddab3da480b3b69ffa0aac7b7878b5a0039e7ab429411`; `data/natives-compat-1794606036.json` (old `_0x` names, ours) `ab1ff637f008725db9b1e7cb6ebf7ae0b562886702745096195e1279f070f96e` |
| [MinHook](https://github.com/TsudaKageyu/minhook) – Tsuda Kageyu | BSD 2-Clause | tag `v1.3.3`, `9fbd087432700d73fc571118d6a9697a36443d88` (fetched at build time) | the licence text | `third_party/LICENSE-MinHook.txt` `2bfff5fa29fc5d1cb2745acfaad9d930e983f5c8dd97e0ec5735d9199cf8f416` |
| [Lua](https://www.lua.org) – PUC-Rio | MIT | 5.4.7, `lua-5.4.7.tar.gz` (downloaded at build time, checked) | the licence text | tarball `9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30`; `third_party/LICENSE-Lua.txt` `64fdf827d7df6666b900505ff5972c533b34b93c363cf718cbba7f4e985a42d1` |
| [ragetools/vi-data](https://github.com/ragetools/vi-data) | none stated | `83e3ab27f58fd6afef54bd1ba0d0a09052468b33` | interior and entity-set names and hashes, generated into `menu/interior_sets_data.h`; the item lists behind `ViceHook_Clothing.tsv` and `ViceHook_Workshop.tsv` | `menu/interior_sets_data.h` `52a45b9836a1bedf1874636da44b2ca44854ced7c4cb96bdd699dbd68f11967d`; `ViceHook_Clothing.tsv` `e9a867df3e6e375b1a828a7ef243aa1da089bc94c8a95c0a6cac49700d7414c9`; `ViceHook_Workshop.tsv` `11ad48b75192f49f2c8e65058dedb7665e64cd2c76194a23c150778e0434dd9f` |
| [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) catalogs – ACDevkit and the Kerosene contributors | MIT | `v0.13.5-alpha` `82374acb6b520dece58300832f698b4c13b481c9` | `src/items_catalog.inc` and `src/weapon_mods_catalog.inc`, unchanged behind a three-line header, as `menu/kerosene_items_catalog.inc` and `menu/kerosene_weapon_mods_catalog.inc` (Give Items, Customize Weapon) | `menu/kerosene_items_catalog.inc` `b2cf570c292af66376e5c58f16f5b42f7c9c26d9f7eb26e927b22cdf7af01b34`; `menu/kerosene_weapon_mods_catalog.inc` `872c08e1c7c4a10aa763cc69551af3a856482d95c47a25fc7ce28090f83ad930` |
| [NotHGM/gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) | MIT | `66a512b7943ac226c3d1a6764b65f2f2eeac1410` | model names, in `data/reference/nothgm/` and `ViceHook_ModelNames.tsv` | `data/reference/nothgm/game_data.tsv` `8c161671be5f908231b8d793d689f33f366aec8be292931cf97cfc717afacc16`; `vehicles.tsv` `f3cbfe65646c58228d9b2a3e10129a48bd917b20cc5f7498e67705a613820042`; `LICENSE` `43253d29d36476ef58db6e0d9fd41bc330fe60dda7a5fd8e9075a08cfe382853`; `ViceHook_ModelNames.tsv` `56503d5740e6153fbbe0b03730cc67a4e307a2325b42d930a82d899cace75b0a` |
| six.mics.dev, gta6.house | none stated | crawled 2026-12-08 to 2026-12-14 | vehicle, ped, animal, prop and weapon preview pictures in `thumbs/`; model classes | `ViceHook_Thumbs.tsv` `f63837210aa493b0cd9c87d593b6bc97a5836ba83745ff4dfa346fab587069d7`; every picture page in `LIBRARY-SHA256SUMS.txt` |
| viced.gg (WAN Interactive Network), gtafits.com (Akrew) | free use with credit (cleared 2026-12-12) | crawled 2026-12-12 to 2026-12-14 | clothing product pictures in `thumbs/` | see `LIBRARY-SHA256SUMS.txt` |
| SixStarMods wiki | none stated | read 2026-12-09 | model names and classes in `ViceHook_ModelNames.tsv` | see above |

### Methods and facts learned (no code copied unless stated)

| Source | Licence | Commit checked | What VINCØ took |
|---|---|---|---|
| [oakboat/gta6master](https://github.com/oakboat/gta6master) | MIT | `c003f0b8ef4bc71f987f0e8abea27a083e6603df` | wallet and balance functions, ownership and story calls of the same build |
| [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) | MIT | `9bdbe08`, `ed2c061` (0.12.1), [`v0.13.5-alpha`](https://github.com/ACDevkit/Kerosene/tree/v0.13.5-alpha) `82374acb6b520dece58300832f698b4c13b481c9` | weather names and force method, banking, six-star wanted level, guard combat settings, teleport method, ped names (`data/peds.txt`); from 0.13.5 (2026-12-18): the item and weapon-part catalogs (copied unchanged, see *Included*), the weapon-part booking (Maxello1's add request, PR #122), Fix Game Weather, the auto-drive road-node and stuck handling (akarakalp's PR #94) |
| [Dev-gu/Riptide](https://github.com/Dev-gu/Riptide) (fork of Kerosene) | MIT | `87bacf7` (1.8.0) | prop names (`data/props.txt`), Superhuman blast, weapon give method for other people |
| [afkarxyz VicePreviews](https://github.com/afkarxyz/vicehook/releases/tag/VicePreviews) | none stated | SHA-256 `0e4b805f…` read 2026-12-16 | 188 prop pictures in `thumbs/` that no other source had |
| [KillianG/gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) | MIT | `f2386b29371d018e0b5a1eb479a899b830a5a404` | cash, bank and stash getters; the map's waypoint address |
| [sn7d/Cookie-Trainer](https://github.com/sn7d/Cookie-Trainer) | MIT | `9cd6ac6cf347831d121271c50e832581719cc9b7` | people and bodyguard commands, control ids and layout, impact-effect probe |
| [letilav0/VISE](https://github.com/letilav0/VISE) | MIT | `81f76bf3e4a48b5b092cae2b6a53da9c9bdb5ca2`, `v0.8.0` `0674cd579013902af0fc9668b1a75a1f4f7d2f48` | research notes: ped spawn arguments, vehicle mods, inventory model, fire-ammo bit; `SET_MINIMAP_HIDE_FOW` (bool) for *Show the whole map* |
| [ragetools/vi-natives](https://github.com/ragetools/vi-natives) | none stated | `a8b349159fd28da7a86da203204b39dc5d92173c` | native research: e.g. the player move-speed multiplier `0x80F03F9F84F9BF26`, the walk cap `0x213B0A1D34B279B2`, item-set and shape-test natives |
| [a0yark/LeonidaX](https://github.com/a0yark/LeonidaX) | MIT | `38edc12c5ec020cab52e5e5ad68740b849c35814` | `REGISTER_PLAYER_VEHICLE`, `SET_VEHICLE_OWNER_PED`, tracker item hashes |
| [ghstace/ghst-trainer](https://github.com/ghstace/ghst-trainer) | GPL-3.0 | `f647749cc4e4aa45eaa61b8e26f0c909a6fc9436` | in-game confirmation of the waypoint teleport and clean-vehicle methods (facts only) |
| [NotHGM/save-garage](https://github.com/NotHGM/save-garage) | GPL-3.0 | `4232e85db6fc4a2ecd35e8611f61f68902dd7c8b`, `81bd97797038f153862b645191b6e7fe57ac8841` (1.64.0) | data reference only: money box sizes and garage items seen in game-written saves; the report that a boost crashes the game on the Pumper and the wheelchair (facts only, our own check) |
| **worldsmith by worldsmithh** and the worldsmith contributors, as used in [Raxu14/palmline](https://github.com/Raxu14/palmline) | GPL-3.0 | palmline `c7b2a49bac5f595aff21534689c222f180fcd876` | the method of the garage experiment: the game's inventory transaction (addresses, argument order), the item map and item layout, garage size from the `garage_0N` item. VINCØ's own code; credited as worldsmith's notice asks |
| [mikakod/MKTrainerVI](https://github.com/mikakod/MKTrainerVI) | GPL-3.0 | `ed568e7ba4f5536f6b1f2d1bb2f9c46d1233cc2a` | read for the garage research only; nothing taken |
| FearLess "GTA VI (Victory)" cheat table | none stated | – | natives and values compared for many rows |
| hexm.net NativeDB | none stated | – | checks of native names, stack slots and script-literal arguments |
| [bizkut/OpenLeonidaLoader](https://github.com/bizkut/OpenLeonidaLoader) | none stated | – | cross-references only |
| [Lechefdev/chiev-vi](https://github.com/Lechefdev/chiev-vi) | GPL-3.0 | – | cross-references only |
| [DurtyFree/gta-vi-data-dumps](https://github.com/DurtyFree/gta-vi-data-dumps) | none stated | – | cross-references only |
| KLVS and Z-ROX (Modmee) | none stated | – | the body-shape method (Player › Body shape) |

### Runtime (not included)

| Project | Licence | |
|---|---|---|
| CNF-Larp / larpcity/larp | GPL-3.0 | the compatibility layer VINCØ is tested on (larpcity checked at `4009a7ec8669b5451444193997129c3048fe9286`; blocked on GitHub since 2026-12-15) |
| VIctory and its forks | – | other compatibility layers (not tested with VINCØ) |

## Privacy and safety

- **No internet.** The menu and ViceHook contain no network code: they connect to nothing, send no telemetry and
  have no update check. Only the build goes online: it downloads its two libraries (MinHook from GitHub, Lua from
  lua.org), the setup script checks that github.com can be reached, and it installs tools with `winget` only after
  you type *Y*.
- **No personal data.** VINCØ reads the game's memory and its own files beside the menu; it does not read your
  documents, accounts or other programs. Logs record game and menu events, not your Windows user name or folders.
  *Copy for bug report* gives only versions, the game build, the layer's file name and the log's file name.
- **Everything stays on your PC.** Logs, settings, discovery lists and the save backups of the garage experiment
  (`saves.before-vinco-garage-<time>` beside your save folder) are written locally and never sent anywhere. The
  clipboard is only written when you click *Copy*.
- **Plugins and Lua mods.** Lua mods run in a sandbox: no `io`, `os.execute`, `package`, `require` or `debug`, files
  only in their own folder, and an instruction and memory limit. `.asi` plugins are native code with full access:
  install only plugins you trust.

## Logs and troubleshooting

Every game start writes a new set of logs to `<mods folder>\ViceLogs\`, named with the start time:
`ViceHook_<date>_<time>.log`, `ViceConsole_…`, `ViceHook_Discovery_…`. Look there first if something does not work,
and attach the newest `ViceHook_…log` to an issue **[here](https://github.com/BattleOnTheRock/VINCO/issues)** (not at ViceHook). *SYSTEM › About › Copy for bug
report* puts the versions, game build and layer on the clipboard.

- **The menu does not open:** check that `ViceHook.dll` and `ViceMenu.asi` are both in the mods folder, and that
  *SYSTEM › About* (or the log) shows game build 1794606036.
- **A row does nothing:** many [Lab] rows are untested; the log line of the row says what the game answered.
- **A native faulted:** ViceHook catches the fault and stops calling that native after three faults in a row for
  the rest of the session. The log names the native.

## Building by hand and tests

Requirements: Windows 10/11 x64, Visual Studio 2022 or newer (or Build Tools 2022) with *Desktop development with C++*,
CMake 3.21+, Git (MinHook is fetched at configure time; Lua 5.4.7 is downloaded and checked by SHA-256), and
Python 3 for the Python checks.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build-windows.ps1
```

or double-click `build-windows.bat`. The script configures, builds (Release), runs the plugin reload test and the
CTest suite, and installs to `package\` (`package\bin` holds the drop-in files, `package\SDK` the plugin SDK). Each
run writes `logs\build-<date>-<time>-<pid>.log`; `OPEN-LATEST-LOG.bat` opens the newest one.

Python checks (no game needed):

```powershell
python -I tests/ui_contract_test.py .
python -I tests/source_sanity.py .
python -I tests/model_names_test.py .
python -I tests/thumb_atlas_files_test.py .
```

Gallery: `python -P -E tools/render_gallery.py --library-data <your mods folder>` renders every page with
`pagerender.exe` (built with the rest; a stand-in `ViceHook.dll` that runs the real `ViceMenu.asi` without the game)
and rewrites the gallery above. It needs Pillow (`pip install --user pillow`) and copies only the libraries' model
lists from the mods folder, never settings or saved positions.

Release zip: `python -I tools/make_release.py --version <x.y.z> --out <folder outside the repository>` packs
`package\bin` and the licence files into `VINCO-<x.y.z>-win64.zip` with `SHA256SUMS.txt` and the release notes.

Plugin authors: the SDK is in `sdk/inc` (C++), the Lua API in [docs/lua-api.md](docs/lua-api.md), and two Lua
examples in `examples/`. Contributions: see [CONTRIBUTING.md](CONTRIBUTING.md).

## Special thanks

- **To cyberleak** – none of this would exist without you. Thank you for opening the door.
- **To every GitHub creator and contributor** – the reverse engineers, native hunters, tool builders, testers and
  everyone who shared research, dumps, scripts and fixes in the open. Every menu row in VINCØ stands on work you
  published for free.
- **To all the keyboard pirates out there** – everyone who helped, tested, reported bugs and kept digging when
  things broke.
- **No paywalls, no gatekeepers, no exclusives** – just people sharing what they know.

## Forks and redistribution

**For now, please do not fork VINCØ or publish copies or modified versions of it.** If you want to build on it,
ship it elsewhere or contribute code, ask the publisher first by opening an [issue](https://github.com/BattleOnTheRock/VINCO/issues).

This is the publisher's request. GitHub's terms let anyone fork a public repository, and the code's MIT licence
(see below) allows copies, so it is not a technical or legal block on the MIT-licensed code.

## Security

Security problems are reported privately, never as a public issue: see [SECURITY.md](SECURITY.md).

## Licence and legal

- The code is under the **MIT licence** ([LICENSE](LICENSE), Copyright (c) 2026 Ethan Aldrich). Third-party parts
  keep their own licences ([NOTICE.md](NOTICE.md)).
- **All rights to the game belong to Rockstar Games and Take-Two Interactive**: Grand Theft Auto, GTA VI,
  Vice City, Leonida and all game code, data, models, names, images and trademarks.
- **Free software – no sale.** VINCØ is given away free of charge, and its authors do not want it sold, bundled with
  paid products or put behind paid access, keys or downloads. If you paid for VINCØ, you were deceived: report the
  seller. Note the limit: the MIT licence itself allows copies of the code to be sold, as long as the copyright and
  licence notice stay with them. The game's content, names and pictures belong to their rights holders, and
  selling them without consent can be copyright infringement (Germany: §§ 97, 106, 108a UrhG; EU: Directive
  2004/48/EC). Details: [docs/LEGAL.md](docs/LEGAL.md).
- Provided as is, without warranty of any kind. Modifying the game can break saves or violate the game's terms of
  service. This notice is not legal advice.
