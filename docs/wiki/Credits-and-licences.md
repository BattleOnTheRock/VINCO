# Credits and licences

## Sources, licences and checksums
Checked on 2026-12-14. *Commit* is the state that was read or included (for included files, the exact source
state; otherwise the state checked last). *SHA-256* is given for every file that ships in this repository.

### Included in this repository

| Source | Licence | Version / commit | What VINCØ includes | SHA-256 of the included file |
|---|---|---|---|---|
| [ViceHook](https://github.com/0x000NULL/vicehook) – Ethan Aldrich (independent; not involved in VINCØ) | MIT | base from the 0.3 line (closest tag `v0.3.2` `10d4c35f53aa0e273ed12e2139699e6cd7b00ed9`); ported from [`v0.9.0`](https://github.com/0x000NULL/vicehook/tree/v0.9.0) `c4f35328796b0b5119c0e2b1412a7839b10870fe`; checked up to `c7bfc9596aec1202cd55a93a6403b3521b374acf`; methods from [`v0.16.0`](https://github.com/0x000NULL/vicehook/tree/v0.16.0) `b0992801087c635fb814ad86db1603e0095e791e` (added 2026-12-18: the 30 s native rescan, the dry-ground search after a teleport; the Lua API's timers, events, JSON, storage and map markers, ported from its `menu/luahost.cpp`; the Map markers example as a built-in mod, unchanged; from [`v0.18.0`](https://github.com/0x000NULL/vicehook/tree/v0.18.0) `a822b7b`, added 2026-12-19: a marker's icon, colour and size for Lua mods; the game's hint box, tips and toasts, `vh.hud`; from [`v0.26.0`](https://github.com/0x000NULL/vicehook/tree/v0.26.0) `6c3daa5fc5b0915ab527b1b29f0f45eeace92674`, added 2026-12-20: the vehicle mass method of `src/handling.cpp` for *Vehicle weight*, the save warning idea of 0.24) | the hook, loader, overlay, console, tracer, SDK and menu base; fault cutoff, give weapon, vehicle part list, landmarks, Lua host, SDL3 pads | `LICENSE` `9e8d8a269b27678d68d53ad7bc4289829d007ada86c7d6bd1e9b8234d0905013` |
| ScriptHook VI NativeDB – modpapi (the repository `github.com/modpapi/scripthook-vi` is no longer available, 404 on 2026-12-18; the included copy is unchanged) | NativeDB: CC BY 4.0 (the rest of that repository is GPL-3.0; none of it is used) | release v0.6.0, `013488cf5df54dd37fa4eea86fb6bb32750ad223` | `nativedb/db/1794606036/native_table_full.json`, unchanged, as `data/natives-1794606036.json`; `natives.h`, `native_table.inc` and `luanatives.h` are generated from it | `data/natives-1794606036.json` `d39da56e9d8fc8e50b5799d1bf8130b9c81d79a2a9a03be53afb0f5cf0cbbd88` (identical to the upstream file); `data/LICENSE-nativedb` `9ba9550ad48438d0836ddab3da480b3b69ffa0aac7b7878b5a0039e7ab429411`; `data/natives-compat-1794606036.json` (old `_0x` names, ours) `ab1ff637f008725db9b1e7cb6ebf7ae0b562886702745096195e1279f070f96e` |
| [MinHook](https://github.com/TsudaKageyu/minhook) – Tsuda Kageyu | BSD 2-Clause | tag `v1.3.3`, `9fbd087432700d73fc571118d6a9697a36443d88` (fetched at build time) | the licence text | `third_party/LICENSE-MinHook.txt` `2bfff5fa29fc5d1cb2745acfaad9d930e983f5c8dd97e0ec5735d9199cf8f416` |
| [Lua](https://www.lua.org) – PUC-Rio | MIT | 5.4.7, `lua-5.4.7.tar.gz` (downloaded at build time, checked) | the licence text | tarball `9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30`; `third_party/LICENSE-Lua.txt` `64fdf827d7df6666b900505ff5972c533b34b93c363cf718cbba7f4e985a42d1` |
| [ragetools/vi-data](https://github.com/ragetools/vi-data) | none stated | `83e3ab27f58fd6afef54bd1ba0d0a09052468b33` | interior and entity-set names and hashes, generated into `menu/interior_sets_data.h`; the item lists behind `ViceHook_Clothing.tsv` and `ViceHook_Workshop.tsv` | `menu/interior_sets_data.h` `52a45b9836a1bedf1874636da44b2ca44854ced7c4cb96bdd699dbd68f11967d`; `ViceHook_Clothing.tsv` `e9a867df3e6e375b1a828a7ef243aa1da089bc94c8a95c0a6cac49700d7414c9`; `ViceHook_Workshop.tsv` `11ad48b75192f49f2c8e65058dedb7665e64cd2c76194a23c150778e0434dd9f` |
| [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) catalogs – ACDevkit and the Kerosene contributors | MIT | `v0.13.5-alpha` `82374acb6b520dece58300832f698b4c13b481c9` | `src/items_catalog.inc` and `src/weapon_mods_catalog.inc`, unchanged behind a three-line header, as `menu/kerosene_items_catalog.inc` and `menu/kerosene_weapon_mods_catalog.inc` (Give Items, Customize Weapon) | `menu/kerosene_items_catalog.inc` `b2cf570c292af66376e5c58f16f5b42f7c9c26d9f7eb26e927b22cdf7af01b34`; `menu/kerosene_weapon_mods_catalog.inc` `872c08e1c7c4a10aa763cc69551af3a856482d95c47a25fc7ce28090f83ad930` |
| [NotHGM/gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) | MIT | `66a512b7943ac226c3d1a6764b65f2f2eeac1410` | model names, in `data/reference/nothgm/` and `ViceHook_ModelNames.tsv` | `data/reference/nothgm/game_data.tsv` `8c161671be5f908231b8d793d689f33f366aec8be292931cf97cfc717afacc16`; `vehicles.tsv` `f3cbfe65646c58228d9b2a3e10129a48bd917b20cc5f7498e67705a613820042`; `LICENSE` `43253d29d36476ef58db6e0d9fd41bc330fe60dda7a5fd8e9075a08cfe382853`; `ViceHook_ModelNames.tsv` `56503d5740e6153fbbe0b03730cc67a4e307a2325b42d930a82d899cace75b0a` |
| six.mics.dev, gta6.house | none stated | crawled 2026-12-08 to 2026-12-14 | vehicle, ped, animal, prop and weapon preview pictures in `thumbs/`; model classes | `ViceHook_Thumbs.tsv` `f63837210aa493b0cd9c87d593b6bc97a5836ba83745ff4dfa346fab587069d7`; every picture page in `LIBRARY-SHA256SUMS.txt` |
| viced.gg (WAN Interactive Network), gtafits.com (Akrew) | free use with credit (cleared 2026-12-12) | crawled 2026-12-12 to 2026-12-14 | clothing product pictures in `thumbs/` | see `LIBRARY-SHA256SUMS.txt` |
| SixStarMods wiki | none stated | read 2026-12-09 | model names and classes in `ViceHook_ModelNames.tsv` | see above |
| VINCØ's own widget art | MIT (part of VINCØ) | rendered 2026-12-19, navigation art added 2026-12-20, by `tools/gen_speedo_atlas.py` (no outside images) | `assets/brand/VINCO_Speedo.png`: speedometer dial, ring, pills, the weather panel and the navigation banner (capsule, badge, turn symbols, arrows) | `a9f1586be57de3fe…` |

### Methods and facts learned (no code copied unless stated)

| Source | Licence | Commit checked | What VINCØ took |
|---|---|---|---|
| [oakboat/gta6master](https://github.com/oakboat/gta6master) | MIT | `c003f0b8ef4bc71f987f0e8abea27a083e6603df` | wallet and balance functions, ownership and story calls of the same build |
| [ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) | MIT | `9bdbe08`, `ed2c061` (0.12.1), [`v0.13.5-alpha`](https://github.com/ACDevkit/Kerosene/tree/v0.13.5-alpha) `82374acb6b520dece58300832f698b4c13b481c9` | weather names and force method, banking, six-star wanted level, guard combat settings, teleport method, ped names (`data/peds.txt`); from 0.13.5 (2026-12-18): the item and weapon-part catalogs (copied unchanged, see *Included*), the weapon-part booking (Maxello1's add request, PR #122), Fix Game Weather, the auto-drive road-node and stuck handling (akarakalp's PR #94); fast health regeneration (SixEyedVixen's PR #68) and the police siren's four parts (Gamen0ut's PR #70); from 2026-12-19: Training Levels (Daniel210191's PR #134, codeApe-7's PR #160, Syarx's PR #100); from [`v0.14.0-alpha`](https://github.com/ACDevkit/Kerosene/tree/v0.14.0-alpha) `393e2f66fbe7aab462365ffdacbc9ae8e5fdb746` (2026-12-20): the default movement profile for Run indoors, auto-drive along the GPS route (D-E-N-U's PR #229, chendaleiQ's PR #181) |
| [Dev-gu/Riptide](https://github.com/Dev-gu/Riptide) (fork of Kerosene) | MIT | `87bacf7` (1.8.0) | prop names (`data/props.txt`), Superhuman blast, weapon give method for other people |
| [afkarxyz VicePreviews](https://github.com/afkarxyz/vicehook/releases/tag/VicePreviews) | none stated | SHA-256 `0e4b805f…` read 2026-12-16 | 188 prop pictures in `thumbs/` that no other source had |
| [KillianG/gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) | MIT | `f2386b29371d018e0b5a1eb479a899b830a5a404` | cash, bank and stash getters; the map's waypoint address |
| [sn7d/Cookie-Trainer](https://github.com/sn7d/Cookie-Trainer) | MIT | `9cd6ac6cf347831d121271c50e832581719cc9b7` | people and bodyguard commands, control ids and layout, impact-effect probe |
| [letilav0/VISE](https://github.com/letilav0/VISE) | MIT | `81f76bf3e4a48b5b092cae2b6a53da9c9bdb5ca2`, `v0.8.0` `0674cd579013902af0fc9668b1a75a1f4f7d2f48`, `v0.9.0` `67ddc83d2fb10d6a43e71c4c5e5bd8ace34ad308`, `v0.9.1` `902c9f34a6e2c81c10f8800f813177667c6a75e6` | from 0.9.1 (2026-12-20): Quit game, the save-in-progress native, the story natives of Story meters; research notes: ped spawn arguments, vehicle mods, inventory model, fire-ammo bit; `SET_MINIMAP_HIDE_FOW` (bool) for *Show the whole map*; the hint box method (through ViceHook 0.18, 2026-12-19); its own notes on weapon-wheel items and phone contacts, read for the decision to leave them out; the explosion tags of 1.0.2.1 (`docs/re-deep`, 2026-12-19: shelling, explosive ammo and impact); the cruise control method of `vehicle_cruise_control.luau` (eased `SET_VEHICLE_FORWARD_SPEED` on all wheels) for the built-in mod and the speedometer's cruise control; vehicle health in 0..1 in this build (re-deep) for the repair arc |
| [ragetools/vi-natives](https://github.com/ragetools/vi-natives) | none stated | `a8b349159fd28da7a86da203204b39dc5d92173c` | native research: e.g. the player move-speed multiplier `0x80F03F9F84F9BF26`, the walk cap `0x213B0A1D34B279B2`, item-set and shape-test natives |
| [a0yark/LeonidaX](https://github.com/a0yark/LeonidaX) | MIT | `38edc12c5ec020cab52e5e5ad68740b849c35814` | `REGISTER_PLAYER_VEHICLE`, `SET_VEHICLE_OWNER_PED`, tracker item hashes |
| [ghstace/ghst-trainer](https://github.com/ghstace/ghst-trainer) | GPL-3.0 | `f647749cc4e4aa45eaa61b8e26f0c909a6fc9436` | in-game confirmation of the waypoint teleport and clean-vehicle methods (facts only) |
| [erfet/VI-FirstPerson](https://github.com/erfet/VI-FirstPerson) | MIT (Copyright (c) 2026 erfet) | `03f6642eb56f451c82c8cfc786a1d00aeb2bbd31` | the field-of-view method: the camera's view-angle store at `0x053AFAC5`, the final-view getter at `0x053D3CD0`, widening only the final frame in tangent space and skipping values it just returned. VINCØ's own stub (`menu/fov_stub.asm`) and filter |
| [ChuangHoward902/gta6-fov-wheel](https://github.com/ChuangHoward902/gta6-fov-wheel) | MIT (Copyright (c) 2026 first_person_native contributors) | `83a740dc494e18d5239c8b00f86bbb634b4fffed` | the same field-of-view method (cross-check of the addresses and the lens scaling); nothing copied |
| [VODKA](https://github.com/skuza-oss/vodka) by skuza | GPL-3.0 | v0.8.1 `da4549a` | facts only, no code (2026-12-19): the game's pause and menu flags and its HUD table (pause and shop menu), the weather state (the two types being blended and how far), the parked-car and scenario-people density getters, the weather patch it shares with Kerosene's fix |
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
| [VODKA](https://github.com/skuza-oss/vodka) by skuza | GPL-3.0 | the compatibility layer VINCØ is tested and developed on since 2026-12-19 (checked at release v0.8.1, `da4549a`); facts only, no code taken |
| CNF-Larp / larpcity/larp | GPL-3.0 | the compatibility layer VINCØ was tested on up to 0.5.0 (larpcity checked at `4009a7ec8669b5451444193997129c3048fe9286`; blocked on GitHub since 2026-12-15) |
| VIctory and its forks | – | other compatibility layers (not tested with VINCØ) |

## Special thanks
- **To cyberleak** – none of this would exist without you. Thank you for opening the door.
- **To every GitHub creator and contributor** – the reverse engineers, native hunters, tool builders, testers and
  everyone who shared research, dumps, scripts and fixes in the open. Every menu row in VINCØ stands on work you
  published for free.
- **To all the keyboard pirates out there** – everyone who helped, tested, reported bugs and kept digging when
  things broke.
- **No paywalls, no gatekeepers, no exclusives** – just people sharing what they know.

## Licence and legal
- The code is under the **MIT licence** ([LICENSE](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE), Copyright (c) 2026 Ethan Aldrich). Third-party parts
  keep their own licences ([NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md)).
- **All rights to the game belong to Rockstar Games and Take-Two Interactive**: Grand Theft Auto, GTA VI,
  Vice City, Leonida and all game code, data, models, names, images and trademarks.
- **Free software – no sale.** VINCØ is given away free of charge, and its authors do not want it sold, bundled with
  paid products or put behind paid access, keys or downloads. If you paid for VINCØ, you were deceived: report the
  seller. Note the limit: the MIT licence itself allows copies of the code to be sold, as long as the copyright and
  licence notice stay with them. The game's content, names and pictures belong to their rights holders, and
  selling them without consent can be copyright infringement (Germany: §§ 97, 106, 108a UrhG; EU: Directive
  2004/48/EC). Details: [docs/LEGAL.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/LEGAL.md).
- Provided as is, without warranty of any kind. Modifying the game can break saves or violate the game's terms of
  service. This notice is not legal advice.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
