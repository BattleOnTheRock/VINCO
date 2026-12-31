# Mods made for other loaders
<!-- old names on purpose, whole file: it names the loaders those mods were made for -->

[← VINCØ](../README.md) · **English** · [Deutsch](COMPATIBILITY.de.md) · [Español](COMPATIBILITY.es.md)

VINCØ looks through your mods folder and tells for every file what it is. Some mods that were not made for VINCØ can run. This page says which ones, and what to do about the others.

> [!IMPORTANT]
> **None of this has been seen in the game with a real mod by somebody else yet.** Everything here was tested outside of the game, with small plugins and scripts of our own that ask for the same functions. Back up your save before you try one, and tell us what happened.

## In short

| What you have | Does it run? |
|---|---|
| Lua mod for VINCØ, in a folder of its own with `main.lua` | yes, this is the normal kind |
| Lua mod for ViceHook, in a folder with `main.lua` | yes, when VINCØ has the functions it uses |
| Single script for VISE (`.luau` or `.lua`) | yes, when VINCØ has the functions it uses |
| Plugin (`.asi`, `.dll`) for ViceHook, VISE or ScriptHook VI | yes, when VINCØ has the functions it asks for, and **only after you have switched that file on** |
| Addon for Kerosene or Riptide | no: it needs that menu itself |
| Loose files of the game (`.rpf`, `.ytd`, `.yft` and so on) | no: VINCØ changes no files of the game |
| Anything for GTA V | no: GTA VI is another game inside |
| 32-bit plugin, .NET plugin, plugin for another processor | no: the game cannot load it |
| Another loader, hook or menu | no: only one hook can be in the game |

*MODS › Library › Made for other loaders* lists the files, with the reason why one does not run and what you can do. Lua scripts that run are normal mods and stand in the library under *All mods*.

## Where to put them

- Lua mods with a folder: `mods\scripts\<name>\`
- Single Lua scripts: `mods\scripts\`
- Plugins: `mods\plugins\` or right in `mods\`
- Not into `mods\VINCO\plugins`: that folder is for plugins made for VINCØ, which start without a question.

VINCØ looks when the mods start, when you choose *Reload all mods* and when you choose *Look again*. It does not look while you play. It reads the files and starts nothing to find out what they are.

## Lua scripts

They run in the same closed space as every Lua mod: no files of your PC, no other programs, no internet. The same question comes first: what the mod may do. A script that fails ends alone.

- Scripts for VISE may be written in Luau. VINCØ translates the usual parts of it. When there is something in it that VINCØ cannot read, it names the line.
- Served for VISE: ticks and waiting, log, time, natives, keys and mouse, events, timers, storage and drawing on the screen. A gamepad is not read: a script goes on with its keys.
- Served for ViceHook: what the page [lua-api.md](lua-api.md) lists, and a layer for functions that ViceHook has and VINCØ calls something else, such as drawing in `vh.draw` and `vh.key_pressed`.
- A script that needs more is not started. The mod's page and the log name what is missing.
- What a single script keeps lies in `mods\scripts\.foreign\<file name>\`.

## Plugins

**Plugins need one more file.** It is not in the main download, because few players need it. On 31 December 2026 it is not on the release page yet: Windows Defender deletes it, which I think is a false alarm, and it comes when Microsoft has cleared it. Then:

1. Download `VINCO-<version>-other-loaders.zip` from the [release page](https://github.com/BattleOnTheRock/VINCO/releases), beside the main zip.
2. Copy its folder `mods` over your mods folder. The file then lies in `mods\VINCO\foreign\ViceHook.dll`. Do not put it right into `mods`: there it would be another hook, and VINCØ stays off.
3. The game may run meanwhile. Then switch the plugin on in the list.

The file is our own code. It has this name because those plugins ask Windows for it. Lua scripts, all mods of VINCØ and plugins made for VINCØ run without it. The setup and the list say so when it is missing.

**A plugin is a program.** It can do everything on your PC that you can do: read, change and send your files. VINCØ cannot fence it in and cannot check it. So:

- Every plugin for another loader is **off** until you switch that file on. VINCØ warns you first.
- Your yes is for this one file. When the file has changed, for example after an update, VINCØ asks again.
- When a plugin crashes in its start, it is switched off. When the game ends right after a plugin was started, it is off the next time, and the list says why. After three errors it is switched off as well.
- With Backspace held while the game loads, or after two starts that ended in a crash, no plugin starts.
- Plugins start one after the other with a second between them, in the order you have set. A new order counts from the next start of the game.

Switching on works while you play. Switching off as well, but not every plugin can be taken out of the memory. Then the list says *Asleep*: nothing of it is called any more, but it stays in the memory until the game ends. What a plugin has changed in the game does not go back by itself.

### What VINCØ has for them

- **ViceHook**: scripts and waiting, natives, keys and mouse, drawing and pictures, notifications, events, rows in the menu, people, vehicles, weapons and vehicle parts, reading the memory, the log. The rows of a plugin stand beside it in the list.
- **VISE**: ticks, scripts, drawing, keys, natives, events, pictures and the log.
- **ScriptHook VI**: scripts, natives, keys, ticks, notifications, pictures, people and the log.

### What VINCØ leaves out on purpose

- Hooks into the code of the game, writing into its memory, and changes to its files. VINCØ could not protect the game against a mistake there.
- Natives of the online world that change something. VINCØ is for the story mode only.
- Drawing by the plugin itself into the picture of the game, and pages in the game's own pause menu.

A plugin for ViceHook that asks for one of these is not loaded, and the list names the function. A plugin for VISE or ScriptHook VI gets the answer "not supported" when it asks, and has to say itself whether it goes on.

## When something goes wrong

1. Switch the plugin off in the list. If the game does not start any more, hold Backspace while the game loads.
2. If that does not help, take the file out of the mods folder.
3. Look into the VINCOHook log (`mods\VINCO\logs`). Lines about plugins begin with `foreign plugin`, lines about the list with `VINCO: foreign mods:`.
4. Tell us the name and the version of the mod, and what the list says. Do not send the mod itself.

What you have said about each plugin is kept in `mods\VINCO\VINCO_Foreign.txt`. Delete it and every plugin is off again.

## For authors

The best way is a version for VINCØ: `sdk/vinco` for plugins, [lua-api.md](lua-api.md) for Lua mods. For the other interfaces VINCØ follows the public headers and documents of ViceHook 0.9 to 0.18 (Ethan Aldrich), VISE 0.8 and 0.9 (letilav0) and the ScriptHook VI table that both of them describe. `getHookVersion` answers 0.12.0. All code behind these names is VINCØ's own.
