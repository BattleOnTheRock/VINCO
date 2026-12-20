# Installation

## Compatibility
| | |
|---|---|
| Game | GTA VI, Xbox Series ("Scarlett") build **1.0.2.1** (`game_scarlett_master.exe`, PE timestamp **1794606036**) |
| Other builds | not supported: natives are bound by id, and rows that use game addresses check the code bytes first and refuse on any other build |
| Mode | offline story mode only; nothing here touches online play |
| Input | mouse and keyboard; since 0.8.5 a game pad can drive the menu too (opt-in: *SETTINGS › Menu › Game pad drives the menu*, RB + d-pad left opens it; in testing). On layers with SDL 3 (VODKA, Larp), ViceHook hands the pads the layer reads on to plugins and Lua mods |
| Linux | confirmed through Wine / Proton, as long as the layer itself runs on Linux (VODKA does: see its Linux guide). VINCØ needs nothing extra there |

### Compatibility layers

VINCØ is a plugin. It runs inside a compatibility layer that starts the game on PC. ViceHook finds the game image
by its debug record (`game_scarlett_master.pdb`), whatever the layer calls the module.

| Layer | Mods folder | Status |
|---|---|---|
| **[VODKA](https://github.com/skuza-oss/vodka)** (built on Larp; Windows, and Linux through Proton) | `mods` beside `vodka.exe` (launcher: *Mods › Folders › Open folder*) | **used for testing and development since 2026-12-19**: VODKA loads `ViceHook.dll` and leaves `ViceMenu.asi` to it; same game build; a user's log ([issue #1](https://github.com/BattleOnTheRock/VINCO/issues/1)) shows the game found and menu, overlay, pad and balances working; 0.5.0 loads there as well |
| CNF-Larp | `mods` beside `larp.exe` | tested up to 0.5.0 (2026-12-19); no longer tested first |
| larpcity/larp and other Larp forks (repository blocked on GitHub since 2026-12-15) | `mods` beside `larp.exe` | expected to work, not tested |
| VIctory | `%LOCALAPPDATA%\victory\mods` | ViceHook itself is tested there by its author; VINCØ is not tested |
| darner, foxhound and other VIctory forks | the layer's own `mods` folder | not tested |

**Where VODKA and VINCØ do the same thing.** VODKA has its own *Dynamic weather fix* and *Rain Fix*; VINCØ keeps
its *Fix game weather* row for the other layers. Both can be on: the weather fix accepts VODKA's patch as it is, and
its status line says when the layer acts on the weather as well. If the weather jumps, switch one of them off.
VODKA's keys (F5 to F10, Alt+Enter, `[` `]`, U/O with 7 to 0) do not overlap VINCØ's (F4, the number pad,
Page Up/Down); the phone guard reads VODKA's own key file (`bindings.ini`).

If you run VINCØ on another layer, please [open an issue](https://github.com/BattleOnTheRock/VINCO/issues) with the result and the first lines of
`ViceLogs\ViceHook_<date>_<time>.log`.

## Quick start
### Option A: prebuilt download

1. Open [Releases](https://github.com/BattleOnTheRock/VINCO/releases/latest) and download `VINCO-<version>-win64.zip`.
   That link is the stable release. Testers find the newer pre-releases (marked *Pre-release*, untested in game) in
   the [full release list](https://github.com/BattleOnTheRock/VINCO/releases) and in [docs/BETA.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/BETA.md).
2. Optional: check it against `SHA256SUMS.txt` from the same release
   (PowerShell: `Get-FileHash .\VINCO-<version>-win64.zip`).
3. Unzip it and copy everything in its `mods` folder into your layer's mods folder (see the table above).
4. Start the game and press **F4** (or **B**).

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
4. Start the game and press **F4** (or **B**).

`SETUP-AND-BUILD.bat /check` only checks the PC and lists what is missing, without installing or building.
To update later: download the new release (option A), or pull the repository and run `SETUP-AND-BUILD.bat` again
(option B). Your settings (`ViceMenu_*.ini`) and the libraries the Discovery Logger filled stay as they are; when
you copy files over by hand, keep them, above all `ViceMenu_Stats.ini` (session stats) and `ViceMenu_Widgets.ini`
(widget places and sizes).

To uninstall, delete `ViceHook.dll`, `ViceMenu.asi`, `VINCO_Logo.png`, `VINCO_Speedo.png`, the `ViceHook_*.tsv` files, the `VINCO-*`
licence files and the `thumbs` folder from the mods folder (and `ViceLogs` and the `ViceMenu_*.ini` settings if you
like). File names keep their
ViceHook names, so existing guides and plugins keep working.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
