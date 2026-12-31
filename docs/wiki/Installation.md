# Installation

What you need, how to install VINCØ, how to update without losing your settings, and how to go back one version.

> [!IMPORTANT]
> **Free to use, not for sale.** By downloading or using VINCØ you accept the [licence](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md): no commercial use, neither of all of it nor of
> parts. This includes servers that sell anything. If you do not agree, please do not download or use it. [In plain words](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE-EXPLAINED.md)

## Compatibility

| | |
|---|---|
| Game | GTA VI, Xbox Series ("Scarlett") build **1.0.2.1** (`game_scarlett_master.exe`, PE timestamp **1794606036**) |
| Other builds | not supported: natives are bound by id, and rows that use game addresses check the code bytes first and refuse on any other build |
| Mode | offline story mode only; nothing here touches online play |
| Input | mouse and keyboard; a game pad can drive the menu too (opt-in: *SETTINGS › Menu › Game pad drives the menu*, RB + d-pad left opens it). It is off at first and **not tested**. On layers with SDL 3 (VODKA, Larp), VINCOHook hands the pads the layer reads on to plugins and Lua mods |
| Linux | confirmed through Wine / Proton with VODKA and versions before 1.0.0. In 1.0.0 the menu stays invisible there; 1.1 draws it another way, which nobody has tried on Linux yet. VINCØ needs nothing extra. Layers without Wine cannot load it: see [Linux and Mac](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#linux-and-mac) |
| Mac | not tested. It can only work with layers that run through Wine or CrossOver: see [Linux and Mac](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#linux-and-mac) |

### Compatibility layers

VINCØ runs inside a compatibility layer that starts the game on PC. It needs one thing from the layer: that it loads `VINCOHook.dll` from its mods
folder. VINCOHook finds the game image by its debug record (`game_scarlett_master.pdb`), whatever the layer calls the module, and starts everything else
of ours itself.

| Layer | Mods folder | Status |
|---|---|---|
| **[VODKA](https://github.com/skuza-oss/vodka)** (built on Larp; Windows, and Linux through Proton) | `mods` beside `vodka.exe` (launcher: *Mods › Folders › Open folder*) | **used for testing and development since 2026-12-19**, with the versions up to the test builds of 1.0.0. The hook that 1.0.0 brings is new; the state of its test in the game is in the [known issues](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/KNOWN-ISSUES.md) |
| CNF-Larp | `mods` beside `larp.exe` | tested up to 0.5.0 (2026-12-19); no longer tested first |
| Tequila (built on VODKA) | `mods` beside `tequila.exe` | recognised, not tested |
| LarpCity and other Larp forks | `mods` beside `larp.exe`, or `%LOCALAPPDATA%\larp\mods` | recognised, not tested |
| clancy-larp | `mods` beside `clancy.exe`, or `%LOCALAPPDATA%\clancy\mods` | recognised, not tested |
| Yotikz | `mods` beside `Yotikz.exe`, the launcher | recognised, not tested. Can take the VINCØ start screen for the game's window like victory-bogdy (below) |
| Jaxe | `mods` beside the program; switch *Mods (mods folder)* on | recognised, not tested |
| VIctory and forks | `%LOCALAPPDATA%\victory\mods` | recognised, not tested |
| victory-bogdy, AMD | `mods` beside `victory-amd.exe` | recognised, not tested. With 1.0.0 the start can end in a white screen ([issue 16](https://github.com/BattleOnTheRock/VINCO/issues/16)): it takes the VINCØ start screen for the game's window. 1.1 waits until the game runs, not tested in the game yet. Its own menu is made for ViceHook and brings that hook along: while it is in `mods`, VINCØ stays off |
| victory-bogdy, NVIDIA | `%LOCALAPPDATA%\Bogdy\mods`, then switch the file on, on the launcher's *Mods* page | recognised, not tested. Its own menu is made for ViceHook and brings that hook along: while it is loaded, VINCØ stays off |
| ReVive | `%LOCALAPPDATA%\VictoryX\mods`, or `mods` beside `revive-runtime.exe` | recognised, not tested |
| JustCity | `%LOCALAPPDATA%\JustCity\mods` | recognised, not tested |
| kestrel-next | `mods` beside `kestrel-next.exe`, or `%LOCALAPPDATA%\kestrel-next\mods` | recognised, not tested |
| Leila | `mods` beside `leila.exe`, or `%LOCALAPPDATA%\leila\mods` | recognised, not tested. F4 opens its own mod menu as well: switch that one off in its launcher |
| DarlingLucia | `%LOCALAPPDATA%\DarlingLucia\Mods`, with native mods allowed in its launcher | recognised, not tested. F4 opens its own mod menu as well: give that one another key |
| vcrr, SixSeven | `mods` beside the program | recognised, not tested |
| larp-more-better, Suspect | `mods` beside the program; Suspect also `%LOCALAPPDATA%\VIctorySuspect\mods` | **VINCØ probably stays off**: they use a game function it needs. Start them with the environment variable `LARP_NO_SPAWN_SPOT_HOOK=1` or `SUSPECT_NO_SPAWN_SPOT_HOOK=1`, not tested. In JustCity the cheats page (`DARNER_CHEATS=0`) and in Palmline the Raxu menu (`PALMLINE_RAXU_MENU=0`) can do the same |
| Palmline | `mods` beside `palmline.exe`, or `%LOCALAPPDATA%\palmline\mods` | recognised, not tested. Its launcher asks once whether `VINCOHook.dll` may be loaded, and again after each VINCØ update |
| Darner, ReVIctory, Kelvaroq, Mandy | the layer's own mods folder, if it has one | their saves are found; whether they load mods is not known |

VODKA 0.9.0 and later keep the folder in `%LOCALAPPDATA%\vodka\mods`; older ones beside `vodka.exe` or in `%LOCALAPPDATA%\larp\mods`. This command
lists the folders it finds on your PC and changes nothing:

```powershell
powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Find
```

**The start screen** comes before the game only where we know that this is safe (VODKA, Tequila and a few more). Some layers take the first window they
see for the game's, and the game then stays white. On those, and on every layer we do not know enough about (all that run as `larp.exe`, too), VINCØ
waits until the game runs, and asks for the licence there. *SETTINGS › Menu › Launch screen at start* brings the screen back on your own wish. The log says
in its first lines which layer was recognised and what was chosen.

**Recognised** means: VINCØ knows the layer by its program, finds its saves for the copy it makes before it changes money or garages, and reads its key
file. *SETTINGS › About* and the log name the layer. A layer it does not know works too, as long as it loads `VINCOHook.dll`.

### Linux and Mac

VINCØ is a Windows program file. It runs wherever the layer runs through **Wine, Proton or CrossOver**, and nowhere else.

| | Can it work? | Status |
|---|---|---|
| Linux, a Windows layer through Wine or Proton (VODKA, LarpCity) | yes | confirmed with versions before 1.0.0. In 1.0.0 the menu stays invisible under Proton ([issue 18](https://github.com/BattleOnTheRock/VINCO/issues/18)); what 1.1 does about it is not tested on Linux yet |
| Linux, PengVIn | **no**: it runs without Wine and only loads Linux mods (`.so`) | not supported |
| Mac, a layer through CrossOver or Wine (MacBox GDK and forks, WinMac, vodka-macos) | perhaps; WinMac loads them only with `WINMAC_MODS=1`, for the others it is not known | not tested |
| Mac, a layer without Wine (BareMetalVI, VIvid) | **no** | not supported |

- Copy everything in the download's `mods` folder into the layer's mods folder by hand. The install script is for Windows.
- Some Wine set-ups cannot carry Direct2D, which draws the menu. VINCØ then uses a **painter of its own**. It is slower and needs no graphics library.
- Letters look best with *Segoe UI*. Without it VINCØ takes *Noto Sans*, *Helvetica Neue*, *DejaVu Sans* or *Liberation Sans*.
- The log's first lines and *SETTINGS › About* name the system, for example *Wine 9.0 on Linux*. Please add them to a report.

**Where VODKA and VINCØ do the same thing.** VODKA has its own *Dynamic weather fix* and *Rain Fix*; VINCØ keeps
its *Fix game weather* row for the other layers. Both can be on: the weather fix accepts VODKA's patch as it is, and
its status line says when the layer acts on the weather as well. If the weather jumps, switch one of them off.
VODKA's keys (F5 to F10, Alt+Enter, `[` `]`, U/O with 7 to 0) do not overlap VINCØ's (F4, the number pad,
Page Up/Down); the phone guard reads VODKA's own key file (`bindings.ini`).

If you run VINCØ on another layer, please [open an issue](https://github.com/BattleOnTheRock/VINCO/issues) with the result and the first lines of
`mods\VINCO\logs\VINCOHook_<date>_<time>.log`.

### Other hooks and plugins

- **Only one hook can run in the game.** <!-- old names on purpose --> A mod that brings a `ViceHook.dll` of its own cannot run beside VINCØ. If one is there, VINCØ stays off for that
  start, and a window says so. Take one of the two out of the mods folder.
- **Plugins (`.asi`) made for ViceHook, VISE or ScriptHook VI** can run when VINCØ has the functions they ask for (in testing: tested outside the game, no real one has run in it yet). Each is off until you switch it on in *MODS › Library › Made for other loaders*. With 1.0.0 they do not run. See [COMPATIBILITY.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/COMPATIBILITY.md).
- **Plugins made for VINCØ** go into `mods\VINCO\plugins`.
- **Lua mods** made for the `vh` functions go on working. They stay where they are, in `mods\scripts`.

## Quick start

**Which version?** [1.1](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/DOWNLOAD.md) (version number 1.1.0) is the newest version and the one to
use. It is not finished: many parts are a first stage and have had little real play time, and much of it has only run in an automatic test in the game so far. So
expect bugs and back up your saves.

**Older versions are outdated and superseded**, all of them from 0.3.4 to 1.0.0. They get no more fixes: crashes and faults found since 0.9.0 are mended
only in 1.0 and later, because the program was written anew. We clearly advise against using them any longer. If you have one, replace it with 1.1: [Update](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#update).
Every release: [releases](https://github.com/BattleOnTheRock/VINCO/releases).

### Option A: prebuilt download

1. Back up your saves.
2. Read [Before you download](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/DOWNLOAD.md), then take `VINCO-<version>-win64.zip` from there.
   Only if you use plugins (`.asi`, `.dll`) made for other loaders, take `VINCO-<version>-other-loaders.zip` as well. **It is not out yet**: [Mods made for other loaders](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/COMPATIBILITY.md#plugins).
   `VINCO-<version>-mods-only.zip` holds the built-in mods alone, for a VINCØ that is installed already; its `READ-ME-MODS-ONLY.txt` says how. With the first zip you do not need it.
3. Optional: check it against `SHA256SUMS.txt` from the same release
   (PowerShell: `Get-FileHash .\VINCO-<version>-win64.zip`). More on this: [Check the download](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/INSTALL.md#check-the-download).
4. Unzip it. Close the game, then either
   - copy everything in its `mods` folder into your layer's mods folder (see the table above), or
   - let the script do it, with a backup of the version you have:

     ```powershell
     powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods"
     ```
5. Start the game. The first time VINCØ shows its licence. Accept it, then press **F4** (or **B**). If you do not accept, the menu and the mods stay off and
   the game goes on as usual; the same keys show the licence again. Your answer is kept on your PC and sent nowhere.

Before the game loads, the launch screen offers a short setup. Three of its steps are about what you see while you play:

- **What do you want to see?** Pick a set, then switch single displays on or off with a click. *Standard* is calm and has no minimap; *Standard with help* has one,
  and arrows on the road as well.
- **How should it look?** Every design to see. One press gives all displays the same one; without a choice nothing is changed.
- **Where should it be?** Everything is arranged already. Drag a display if you want it elsewhere; *Put in order* arranges all of them again.

If you have used VINCØ before, the steps begin with the displays you have now, and nothing changes unless you change it there. More about them:
[Widgets, phone and map](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/WIDGETS.md#in-the-setup).

Get VINCØ only from this repository's Releases page.

### Check the download

**The checksum** says that your file is complete and the one on the release page. In the folder with the zip:

```powershell
(Get-FileHash .\VINCO-<version>-win64.zip -Algorithm SHA256).Hash
Select-String -Path .\SHA256SUMS.txt -Pattern 'win64.zip'
```

Both have to show the same 64 characters; capitals do not matter. `SHA256SUMS.txt` also lists every file inside the zip.

**The proof of origin** is planned for a later version; 1.0.0 and 1.1.0 have none. GitHub then certifies that the zip was built by the workflow
`release-package.yml` of this repository, and from which commit. When the release page says that a version has it, you can ask with the
[GitHub CLI](https://cli.github.com):

```powershell
gh attestation verify .\VINCO-<version>-win64.zip --repo BattleOnTheRock/VINCO --signer-workflow BattleOnTheRock/VINCO/.github/workflows/release-package.yml --source-ref refs/tags/v<version>
```

It works for a single file as well, for example `VINCOHook.dll` or `VINCO.asi` in your mods folder. If the program asks you to sign in, `gh auth login` does that; any
GitHub account will do. An error means that this exact file was not built there: do not use it, and get it from the Releases page again.

What it does not do:

- It is **not a Windows signature**. Windows shows no publisher, SmartScreen can still warn, and a virus scanner can still raise a false alarm.
- It says where a file comes from, not that it has no faults.

**The menu's own check.** At the first start of a version VINCØ asks once whether it should compare its files with the signed list that came with it
(`mods\VINCO\VINCO-CHECK.txt`). It finds damaged, missing, swapped and added files, and mods that somebody changed. It sends nothing and changes nothing, and *Skip (Esc)*
ends it at any time. Later: *SETTINGS › System › Check the files again*. It cannot find a menu that was forged as a whole: such a menu could simply say that all is well.
Only the checksum above, taken from our Releases page, shows that. The page also gives the SHA-256 of `VINCOHook.dll` and `VINCO.asi`; both stand in `SHA256SUMS.txt`.

### What is in the mods folder then

```text
mods\
  VINCOHook.dll      the hook, the only file of ours that the layer loads
  scripts\           Lua mods: ours, and those you add
  VINCO\             everything else of ours
    VINCO.asi        the menu, started by the hook
    logs\            the logs
    plugins\         room for plugins made for VINCØ
    VINCO_*.ini      your settings
    ...              pictures, lists, languages, map names, licence files
```

In the layer's launcher VINCØ is one entry with one switch. The hook and the menu belong together: always copy the whole `mods` folder of a download, never single
files. If a part is missing or from another version, a message says so.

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

## Update

1. Close the game and back up your saves.
2. Run `install-vinco.ps1` from the new zip (option A), or pull the repository, run `SETUP-AND-BUILD.bat` again and copy the files
   (option B).

The script puts the version you have into `VINCO-backups` in your mods folder first; the newest three backups are kept, and any that may hold more than VINCØ's files (from versions up to 0.10.0, or with the hook of another mod in it) until you delete it. It
downloads nothing, and it never touches your settings, your logs or Lua mods that are not from VINCØ. It checks the files of the download first. When a step fails,
everything is put back as it was, and it says why.

**A mod of somebody else in a folder with the name of one of ours** (`scripts\taxi`, `scripts\pet` ...) stays as it is, with every update. The script leaves
our mod of that name out and says so. If you want ours, move the other folder out of `scripts` and run the script again. When you copy by hand, leave our
folder of that name out yourself, or the two get mixed. If you changed files of one of our mods, your files go to `VINCO-backups\changed-files-<time>` when
an update replaces them; that folder stays until you delete it.

### From 0.10.0 or older to 1.0.0

VINCØ moved into a folder of its own, `mods\VINCO`. With the script there is nothing else to do. **By hand** you copy the same as for a new installation, and
the first start of 1.0.0 does the rest:

- **The old program files are switched off** <!-- old names on purpose -->, so that never two menus run: `ViceHook.dll`, `ViceMenu.asi` and `VincoStudio.dll` in `mods` get the
  ending `.disabled`. Nothing is deleted.
- **Your settings are copied** into `mods\VINCO`, together with your lists, saved looks, statistics, packs of map names and backups. The old files stay as they
  are, and a file that is already in `mods\VINCO` is never replaced. Rows that have a new name in 1.0.0 take over what was set, pinned or put on a key under the old one.
- **It can take one more start.** If the layer loaded the old version first, a window says: *"VINCØ 1.0 is installed, but this time the old version was loaded
  first. It is switched off now. Please restart the game once."* That start only tidied up; the menu comes with the next one.

What you may do afterwards:

- Delete the old files in `mods`; they are not used any more. The old picture folder `thumbs` alone has about 300 MB. *SETTINGS › About › Diagnostic centre and
  rollback* says how much is left. The script moves them into its backup for you.
- Delete the old single mods in `mods\scripts` that are parts of *Better Life* now: `cruise-control`, `economy`, `flash-to-pass`, `hardcore`, `houses`,
  `injuries`, `map-markers`, `needs`, `police-supremacy`, `route-arrows`, `sleep`, `threat-arrows`, `world-events`. The script moves
  them into its backup; what they have saved (`store.json`) stays. A mod of somebody else with one of these names is not meant: the script leaves it where it is
  and says so. While a mod of one of these names is on, the same part of *Better Life* stays off.

### Where your things are

**Everything of yours is in `mods\VINCO`**; what a Lua mod saves is in its folder in `mods\scripts` (`store.json`). For a copy of your own, take these two folders.

| File in `mods\VINCO` | Holds |
|---|---|
| `VINCO_*.ini` | all settings |
| `VINCO_Stats.ini` | the session stats of all time |
| `VINCO_Widgets.ini` | places, sizes and looks of the widgets |
| `VINCO_GameMap.ini` | only while the game's small map is hidden: what its setting was before |
| `VINCO_Looks.ini`, `VINCO_Body.ini`, `VINCO_WeaponBuilds.ini` | your saved looks, single body values and weapon builds |
| `VINCO_Catalog.tsv`, `VINCO_Candidates.tsv`, `VINCO_UserNames.tsv` | what the Discovery Logger found while you played |
| `VINCO_Backups` | copies of your settings that the menu made |

## Go back

This is a safety net for an update that went wrong, not a recommendation: every version before 1.1 is outdated and gets no more fixes. If something
does not work in 1.1, please [tell us](https://github.com/BattleOnTheRock/VINCO/issues).

With the game closed:

```powershell
powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "D:\Games\vodka-win64\mods" -Rollback
```

It sets the files of the present version aside and puts the backup in their place. What your Lua mods have saved stays as it is now. It also works when you
updated by hand from 0.10.0 or older: then it takes 1.0.0 out and switches the old files on again. `-List` shows the backups instead. *SETTINGS › About › Diagnostic centre
and rollback* in the menu shows the state of your installation and takes back a change of the settings.

**By hand, from 1.0.0 to an older version:** <!-- old names on purpose --> add `.disabled` to `VINCOHook.dll`, then take `.disabled` away from `ViceHook.dll` and `ViceMenu.asi`. Do both:
as long as `VINCOHook.dll` is active, it switches the old files off again.

After an update by hand the mods in `mods\scripts` are still the new ones, whichever way you go back: copy the folder `scripts` of the older download over them.

The old version finds its settings as they were on the day of the update. **What you changed in 1.0.0 is not carried back**; it stays in `mods\VINCO` for the next
time. The other way round it is the same: the old settings are taken over once, so what you change in the old version after that does not come along.

## Uninstall

With the game closed, delete from the mods folder:

- `VINCOHook.dll`
- the folder `VINCO`. Your settings and logs are in it; keep a copy if you may come back
- the Lua mods of ours in `scripts` ([the list](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MODS.md))
- `VINCO-backups`, if you do not want to go back any more

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
