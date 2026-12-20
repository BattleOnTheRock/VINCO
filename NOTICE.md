# Third-party material and sources

VINCØ (a ViceHook inspired Modmenu) is built on ViceHook by Ethan Aldrich. **VINCØ is an independent project:
ViceHook and its author have no part in it and do not support it. Report VINCØ bugs and wishes only at
<https://github.com/BattleOnTheRock/VINCO/issues>, never to ViceHook.**

This file lists everything else it
uses or learned from, with the licence and what exactly was taken. Last checked: 2026-12-14. Commits and SHA-256 checksums of every source are in the README, section
"Sources, licences and checksums".

## Code and data in this repository

### ViceHook (MIT)

The base of the project: script hook, `.asi` loader, native invoker, overlay, console, tracer, SDK and the original
ViceMenu, from [ViceHook](https://github.com/0x000NULL/vicehook): a working copy from the 0.3 line (closest tagged
release `v0.3.2`, `10d4c35f53aa0e273ed12e2139699e6cd7b00ed9`; called 0.3.4 in this repository). Ported later: the
native fault cutoff (0.4.0), and from 0.7.0 to 0.9.0 (2026-12-13) `giveWeapon` and the 117-weapon list, the vehicle part list
(`src/vehparts.cpp`), landmarks (`menu/landmarks.h`), the Lua mod host (`menu/luahost.*`, `docs/lua-api.md`,
`examples/`), SDL3 pad hooks, and the ideas of saved positions, prop editor, saved cars, second keys and About.
Added 2026-12-18 from ViceHook v0.16.0 (`b0992801`): the Lua API's timers, events, JSON, storage, `vh.joaat`,
`vh.has`, `vh.give_weapon` and map markers (`menu/luahost.cpp`, ported from its `menu/luahost.cpp`; the marker natives
as its `src/spawn.cpp` calls them, a method VISE found), and the built-in mod `mods-builtin/scripts/map-markers`
(its example `examples/map-markers`, unchanged). Added 2026-12-19: `vh.key_down` (its name and rules) and the wallet
pay-out behind `vh.cash_take` (`walletTakeCash` in `menu/menu.cpp`: the address, reason and arguments its `moneyAdd`
uses for a negative amount, `src/spawn.cpp` and `src/patterns.cpp`).
Copyright (c) 2026 Ethan Aldrich, MIT licence ([LICENSE](LICENSE)).

### GTA VI NativeDB from ScriptHook VI (CC BY 4.0)

`data/natives-1794606036.json` is the GTA VI NativeDB from ScriptHook VI (`github.com/modpapi/scripthook-vi`, no longer available since 2026-12-18)
(`nativedb/db/1794606036/native_table_full.json`, release v0.6.0, commit `013488c`), licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (`data/LICENSE-nativedb`), included unchanged.
`sdk/inc/natives.h`, `src/native_table.inc` and `menu/luanatives.h` are generated from it (`tools/gen_natives.py`,
`tools/luanatives.py`). `data/natives-compat-1794606036.json` lists the old `_0x` names of the 224 natives
that v0.6.0 named; the generator keeps them as aliases so older mods still build. The licence covers only the rights its contributors hold in the database; it grants
nothing over GTA VI or other Rockstar Games / Take-Two material. No ScriptHook VI code is used.

### MinHook (BSD 2-Clause)

ViceHook links [MinHook](https://github.com/TsudaKageyu/minhook) v1.3.3, fetched at build time.
Copyright (C) 2009-2017 Tsuda Kageyu; portions Copyright (c) 2008-2009 Vyacheslav Patkov (Hacker Disassembler
Engine). Full licence text: [third_party/LICENSE-MinHook.txt](third_party/LICENSE-MinHook.txt) (installed with
every build).

### Lua 5.4.7 (MIT)

Lua mods run on [Lua](https://www.lua.org) 5.4.7, downloaded at build time and checked by SHA-256.
Copyright (C) 1994-2024 Lua.org, PUC-Rio. Full licence text:
[third_party/LICENSE-Lua.txt](third_party/LICENSE-Lua.txt).

### Kerosene (MIT)

Two parts are adapted from [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) 0.13.0 (`04aca3f`): the bank deposit
as a transaction of the game (`vhbank` in `menu/menu.cpp`, from `src/wallet.cpp`; PR #98 by realKarasu, PR #125 by
Storm) and the body armour steps (`menu/armour.inc`, from `src/player.cpp`, `src/metaped.cpp` and `src/wardrobe.cpp`;
PR #68 by SixEyedVixen, the clothing path after nvianin). Copyright (c) 2026 ACDevkit and the Kerosene contributors. Full
licence text: [third_party/LICENSE-Kerosene.txt](third_party/LICENSE-Kerosene.txt).

Added 2026-12-18, from Kerosene v0.13.5-alpha (`82374acb`), in `menu/kerosene_ports.inc`:
- `menu/kerosene_items_catalog.inc` and `menu/kerosene_weapon_mods_catalog.inc` are Kerosene's `src/items_catalog.inc` and
  `src/weapon_mods_catalog.inc`, copied unchanged behind a header that names their source and licence.
- Customize Weapon adapts the weapon-part booking of `src/weaponmods.cpp` and `src/wallet.cpp` (`addItemTo`, and the add
  request `addItemAt` from Maxello1's PR #122).
- Fix game weather adapts `src/weatherfix.cpp` (Kerosene's own work from the findings of lowbit, VI-Patch, sov87 /
  maxdoorman and the larp authors).
- The auto-drive's road node and stuck handling follow `src/autodrive.cpp` (akarakalp's PR #94).
- Fast health regeneration follows `src/player.cpp` (`regenTick`, SixEyedVixen's PR #68); the police siren uses the
  four parts and the method of `src/siren.cpp` (Gamen0ut's PR #70), put on with ViceHook.dll's own part routine.

Added 2026-12-19, from the same Kerosene v0.13.5-alpha:
- `menu/service_vehicles.inc`: the police, coast guard, military and taxi preset list of `data/vehicles.txt` and the
  preset method with its keep-the-body list of `src/vehpresets.cpp`.
- `menu/uniforms.inc`: "Wear Their Look" after `src/looks.cpp` (dschmidt10's PR #26; the call order of the game's look
  routines was found by the Protagonist Swap Mod, GPL-3.0, facts only), and the "Extra Pieces" of
  `src/wardrobe_catalog.inc` (tactical and military gear, police and security gear, uniforms and workwear: item, pack,
  name, gender and kit pins, generated into our table) with the kit pin method of `src/wardrobe.cpp`.
- No key needed for spawned vehicles follows `src/nokey.cpp` (Gamen0ut's PR #54).
- Marker icons, colours and sizes for Lua mods follow ViceHook v0.18.0 (`a822b7b`, MIT): `menu/luahost.cpp` and the
  natives of `src/spawn.cpp`.

Added 2026-12-20 (methods, rewritten; no files copied):
- Kerosene v0.14.0-alpha (`393e2f6`): *Run indoors* also sets the game's default movement profile (ped config flag
  535, `src/indoor_sprint.inl`); *Auto-drive to the waypoint* follows the game's GPS route with driving flag
  0x4000000 and falls back to the road node when it stops getting closer (`src/autodrive.cpp`: D-E-N-U's PR #229,
  recovery idea from chendaleiQ's PR #181).
- VISE v0.9.1 (`902c9f3`, MIT, Copyright (c) letilav0): *Quit game* (confirm, window close, forced end after 10 s;
  `plugins/vise-menu/src/pause_quit_logic.hpp`), the save-in-progress native for the save warning, and the story
  natives of *Story meters* (relationship value; temperament score and bands, credited there to Kerosene's research).
- ViceHook v0.26.0 (`6c3daa5`, MIT, Copyright (c) Ethan Aldrich): *Vehicle weight* follows `src/handling.cpp` (the
  way to a vehicle's handling component through the max-speed native's code, and the mass check); the save warning
  follows the idea of ViceHook 0.24.
- `menu/training.inc` adapts `src/training_data.cpp` (Training Levels by Daniel210191, PR #134; the rewards on max
  health and stamina by codeApe-7, PR #160; the character attributes by Syarx, PR #100): the record's layout, the
  search through the story VM's character map and the checked writes. Our changes: the arena's pages are checked once
  per arena, and the search runs only when asked.
- `menu/hud.inc` (the game's hint box, tips and toasts) follows `hudHint` and `hudNotice` of ViceHook v0.18.0
  `src/spawn.cpp` (MIT), which have the method from VISE (`core/src/hud_hint.cpp`, MIT); the byte patterns were turned
  into the places they have in game build 1.0.2.1 and are checked in memory before any call.
The same copyright and licence apply to these parts.

### Generated headers from ragetools/vi-data

`menu/interior_sets_data.h` (interiors and entity sets) is generated by `tools/gen_interior_sets.py` from
`interiors.json` of [ragetools/vi-data](https://github.com/ragetools/vi-data). That repository states no licence;
the header holds names and hashes of the game's interiors only.

## Methods and facts learned from other projects (no code copied)

| Source | Licence | What we took |
|---|---|---|
| [oakboat/gta6master](https://github.com/oakboat/gta6master) | MIT | wallet and balance functions, ownership and story calls of the same build |
| [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) | MIT | weather names and force method, banking, six-star wanted level (PR #58), guard combat settings, teleport method, ped names, run speed force and its measurements, riot mode (adapted code: see *Kerosene* above); the rules of the built-in mod *Bounty* (its `examples/library-addon`) |
| [Dev-gu/Riptide](https://github.com/Dev-gu/Riptide) (fork of Kerosene) | MIT | prop names, Superhuman blast, weapon give method for other people, lightning strike |
| [KillianG/gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) | MIT | cash/bank/stash getters, the map's waypoint address |
| [sn7d/Cookie-Trainer](https://github.com/sn7d/Cookie-Trainer) | MIT | people and bodyguard commands, control ids and layout |
| [letilav0/VISE](https://github.com/letilav0/VISE) | MIT | research notes: ped spawn arguments, vehicle mods, inventory model; the screen fade natives' layout (not used yet); the explosion tags of 1.0.2.1 (tank shell, rocket, grenade); the built-in mods *Courier jobs* (after `delivery_flow_demo`) and *Cruise control* (after `vehicle_cruise_control.luau`), the same cruise method in the speedometer; vehicle health in 0..1 (repair arc) |
| [ragetools/vi-natives](https://github.com/ragetools/vi-natives) | none stated | native research, e.g. the player move-speed multiplier `0x80F03F9F84F9BF26` and the walk cap `0x213B0A1D34B279B2` used by Fast run and Run indoors |
| [a0yark/LeonidaX](https://github.com/a0yark/LeonidaX) | MIT | `REGISTER_PLAYER_VEHICLE`, `SET_VEHICLE_OWNER_PED`, tracker item hashes |
| [ghstace/ghst-trainer](https://github.com/ghstace/ghst-trainer) | GPL-3.0 | in-game confirmation of the waypoint teleport and clean-vehicle methods (facts only) |
| [NotHGM/save-garage](https://github.com/NotHGM/save-garage) | GPL-3.0 | data reference only: money box sizes and garage items seen in game-written saves |
| [erfet/VI-FirstPerson](https://github.com/erfet/VI-FirstPerson) | MIT, Copyright (c) 2026 erfet | the field-of-view method (store at `0x053AFAC5`, final-view getter `0x053D3CD0`, final frame only, anti-echo); our own stub and filter |
| [ChuangHoward902/gta6-fov-wheel](https://github.com/ChuangHoward902/gta6-fov-wheel) | MIT, Copyright (c) 2026 first_person_native contributors | cross-check of the same field-of-view method |
| [skuza-oss/vodka](https://github.com/skuza-oss/vodka) (VODKA) | GPL-3.0 | facts only: pause and menu flags, HUD table, weather state, density getters (`menu/game_state.inc`) |
| **worldsmith by worldsmithh** and the worldsmith contributors (WorldSmithTrainerVI; its repository was not public on 2026-12-14), as used in [Raxu14/palmline](https://github.com/Raxu14/palmline) | GPL-3.0 | method of the garage experiment: the game's inventory transaction (addresses, argument order), the item map and item layout, garage size from the `garage_0N` item. Our own code (`menu/garage_items.h`, `garageCopyToExtraSpot` in `menu/menu.cpp`); credited as their notice asks |
| [mikakod/MKTrainerVI](https://github.com/mikakod/MKTrainerVI) | GPL-3.0 | read for the garage research only; nothing taken |
| FearLess "GTA VI (Victory)" cheat table | – | natives and values compared for many rows |
| hexm.net NativeDB | – | checks of native names, stack slots and script-literal arguments |
| [bizkut/OpenLeonidaLoader](https://github.com/bizkut/OpenLeonidaLoader) | none stated | cross-references only |
| [Lechefdev/chiev-vi](https://github.com/Lechefdev/chiev-vi) | GPL-3.0 | cross-references only |
| [DurtyFree/gta-vi-data-dumps](https://github.com/DurtyFree/gta-vi-data-dumps) | none stated | cross-references only |
| KLVS and Z-ROX (Modmee) | – | the body-shape method (Player › Body shape) |

## Picture and name library

These files make the libraries show names and pictures. They are included so the menu works out of the box; each
source is credited here (see README, "Picture and name library"):

| File | Sources |
|---|---|
| `ViceHook_ModelNames.tsv` | [NotHGM/gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) (MIT), ragetools/vi-data, Kerosene ped list and Riptide prop list (MIT), SixStarMods wiki, six.mics.dev and gta6.house classes, names confirmed in game |
| `ViceHook_Clothing.tsv`, `ViceHook_Workshop.tsv` | ragetools/vi-data `items.json` |
| `ViceHook_Thumbs.tsv`, `thumbs/` | vehicle, animal, ped, prop and weapon pictures from six.mics.dev and gta6.house; clothing pictures from viced.gg (WAN Interactive Network) and gtafits.com (Akrew), 188 props from [afkarxyz VicePreviews](https://github.com/afkarxyz/vicehook/releases/tag/VicePreviews) |

The clothing pictures of viced.gg and GTA Fits may be used free of charge with this credit (cleared 2026-12-12).
Thank you!

## Runtime (not included)

VINCØ runs inside a compatibility layer that starts the game on PC: CNF-Larp (tested), its forks, or VIctory and
its forks. None of them is part of this repository; each belongs to its authors.

## Game

VINCØ contains no game code, data or assets. You need your own copy of the game. Grand Theft Auto, GTA VI,
Vice City and Leonida are trademarks of Take-Two Interactive; all rights to the game belong to Rockstar Games and
Take-Two Interactive. This project is not affiliated with Rockstar Games, Take-Two, the layer authors, or the
authors of Script Hook V.
