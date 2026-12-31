# Notices: the parts of VINCØ that belong to others

VINCØ itself (its code, Lua mods, texts, its own tables and pictures) is offered under the PolyForm Noncommercial License 1.0.0:
[LICENSE.md](LICENSE.md). The parts on this page belong to others and are not covered by that licence. Where their makers gave a licence, it
goes on to hold, and the limits of VINCØ's licence do not apply to these parts: whatever their licences allow, they still allow.

- **Which licence holds for which file:** [licences.tsv](https://github.com/BattleOnTheRock/VINCO/blob/main/licences.tsv) in the repository. Every published file is in it exactly once, and `tools/check_licences.py` checks that.
- **Who VINCØ learned from,** without holding their code: [CREDITS.md](CREDITS.md).
- **Passing VINCØ on,** changed or not? Pass this page on as well. It holds every licence text you need for the parts of others.

## At a glance

| Part | By | Licence | Where |
|---|---|---|---|
| [MinHook](#minhook) 1.3.4 | Tsuda Kageyu; Vyacheslav Patkov | BSD 2-Clause | inside `VINCOHook.dll` |
| [Lua](#lua) 5.4.9 | Lua.org, PUC-Rio | MIT | inside `VINCO.asi` |
| [miniz](#miniz) 3.0.2 | RAD Game Tools and Valve Software; Rich Geldreich and Tenacious Software LLC | MIT | inside `VincoStudio.dll` |
| [GTA VI NativeDB](#gta-vi-nativedb) 0.6.0 | modpapi and the GTA VI NativeDB contributors | CC BY 4.0 | names of the game's functions |
| [GTA 6 hash database](#gta-6-hash-database) | NotHGM | MIT | names of models, clothes and parts |
| [Kerosene's lists](#kerosenes-lists) | ACDevkit and the Kerosene contributors | MIT | names and groups of models, names of vehicle parts |
| [Mission starts](#mission-starts) | Ethan Aldrich | MIT | 149 starting points of the story's missions |
| [Colours of markers](#colours-of-markers) | Ethan Aldrich | MIT | the numbers of ten colours for markers on the map |
| [Street Names](#street-names) 0.7.0 | the Street Names authors | MIT | names of roads |
| [Map data](#map-data) | gtadb.org and contributors; fbritoferreira and contributors | CC BY 4.0 | places, regions, positions |
| [Pictures in the libraries](#pictures-in-the-libraries) | viced.gg, gtafits.com, six.mics.dev, gta6.house, gta6.gg with LeonidaPedia, VicePreviews | not ours: ask the makers | `thumbs/`, and shown in the galleries |
| [Tables without a stated licence](#tables-without-a-stated-licence) | ragetools | not ours: ask the makers | two lists of the menu |

## Libraries

### MinHook

[MinHook](https://github.com/TsudaKageyu/minhook) 1.3.4 by Tsuda Kageyu (commit `c3fcafdc10146beb5919319d0683e44e3c30d537`) lets the hook change where a
function of the game leads. It holds the Hacker Disassembler Engine by Vyacheslav Patkov. Fetched when VINCØ is built, used unchanged.
Text: [BSD 2-Clause](#bsd-2-clause).

### Lua

[Lua](https://www.lua.org) 5.4.9 by Lua.org, PUC-Rio, runs the Lua mods. Fetched when VINCØ is built and checked by its SHA-256
(`2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6`), used unchanged.
Text: [MIT](#mit-licence).

### miniz

[miniz](https://github.com/richgel999/miniz) 3.0.2 by RAD Game Tools and Valve Software, Rich Geldreich and Tenacious Software LLC, only its unpacking part
(`studio/third_party/miniz/`), reads compressed data for the 3D preview. Used unchanged.
Text: [MIT](#mit-licence).

## Open data

### GTA VI NativeDB

`data/natives-1794606036.json` is the GTA VI NativeDB 0.6.0 of ScriptHook VI by modpapi and its contributors, licensed under [CC BY 4.0](#cc-by-40) and
included unchanged (commit `013488cf5df54dd37fa4eea86fb6bb32750ad223`; the project's page is no longer online). Its SHA-256:
`d39da56e9d8fc8e50b5799d1bf8130b9c81d79a2a9a03be53afb0f5cf0cbbd88`. A copy of the licence lies beside it: `data/LICENSE-nativedb`.

Made from it, and under the same licence:

- `sdk/vinco/natives.h`, `hook/native_table.inc` and `menu/luanatives.h`, by `tools/native_lists.py`. Changed: put into other forms, sorted, some types and names corrected;
- `menu/used_natives.inc`, by `tools/used_natives.py`. Changed: only id and name of the functions the menu calls;
- `data/natives-compat-1794606036.json`, a list of ours. Changed: only the 224 functions that got a name in 0.6.0, each with its older name;
- `examples/vinco-api.lua`, which holds the names, too, together with VINCØ's own functions by BattleOnTheRock. <!-- keep while: examples/vinco-api.lua -->

The corrections stand in `data/natives-corrections.tsv`. They are VINCØ's own work, by BattleOnTheRock, and offered under CC BY 4.0 as well, so that the database can take them over.
The licence covers the rights its contributors hold in the database, and nothing of the game.

### GTA 6 hash database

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

Text: [MIT](#mit-licence).

### Kerosene's lists

From the lists of [Kerosene](https://github.com/ACDevkit/Kerosene) 0.13.5 (commit `82374acb6b520dece58300832f698b4c13b481c9`) and of its fork
[Riptide](https://github.com/Dev-gu/Riptide) 1.16.2, whose licence names the same holders:

- `VINCO_ModelNames.tsv`: names of people, animals and some props, the groups of the vehicles and of most props. Changed: chosen, joined with other names, sorted into groups of our own;
- `VINCO_Workshop.tsv`, the rows that end with `Kerosene`: names of vehicle parts. Changed: only number and name of the parts are kept;
- `tools/studio_models/vehicles.tsv`, and so `studio/data/model_index.inc`: the rims and tyres of 225 vehicles. Changed: only the first rim and the first tyre are kept;
- `mods-builtin/scripts/better-life/parts/needs/main.lua`: which things of the game are food or drink. Changed: only their numbers are kept, sorted into groups of our own.
- `mods-builtin/scripts/better-life/parts/home/pieces.txt`: some of the keys were found with these names, as said above.
- `tools/goods_pictures.tsv`, the goods that have a picture. Changed: only key and name; which picture belongs to it, and why, is ours.
- `mods-builtin/scripts/better-life/parts/inventory/signs.txt` and the list `THINGS` in `tools/bag_food.py`: tools, valuables, finds and papers. Changed: only the keys; the symbols are ours.

Text: [MIT](#mit-licence).

### Mission starts

The 149 starting points of the story's missions in `menu/mission_starts.h` were read out of the game's scripts by [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich.
Changed: only the form.
Text: [MIT](#mit-licence).

### Colours of markers

Which ten numbers of the game stand for the colours of markers on the map in `menu/marker_colours.h` was found out by [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich.
Changed: only the form.
Text: [MIT](#mit-licence).

### Street Names

The codes and names of the roads in `menu/street_data.h` and the labels of the streets in `mapnames/10-leonida.tsv` come from
[street-names](https://github.com/DarthPotato/street-names) 0.7.0 by the Street Names authors. Changed: water, state, counties and outlines left out, one name written in capitals.
Text: [MIT](#mit-licence).

### Map data

Both collections are licensed under [CC BY 4.0](#cc-by-40):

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

## Pictures in the libraries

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

## Tables without a stated licence

The maker of these collections published them without saying what others may do with them. The tables are excluded from the licence of VINCØ. We name the maker and cannot
give you rights in them; if you want to use them elsewhere, ask the maker. Single facts in them, such as the name of a thing in the game or its number, belong to nobody.

| File | What it holds | By |
|---|---|---|
| `menu/interior_sets_data.h` | which furnishing belongs to which of 687 rooms | ragetools, [vi-data](https://github.com/ragetools/vi-data) (commit `83e3ab27f58fd6afef54bd1ba0d0a09052468b33`) |
| `VINCO_Clothing.tsv`, only its part two | names of 566 clothes that the [GTA 6 hash database](#gta-6-hash-database) does not name | the same <!-- keep while: *_Clothing.tsv --> |

If one of these collections is yours and you do not want it here, open an [issue](https://github.com/BattleOnTheRock/VINCO/issues) and it will be taken out.

## The game, the layer, the fonts

- Grand Theft Auto, GTA VI, Vice City and Leonida belong to Rockstar Games and Take-Two Interactive. VINCØ contains no code and no files of the game; you need your own copy of it.
  Names of models, items and places, and what pictures show of the game, come from the game: all rights in them stay with Rockstar Games and Take-Two.
  VINCØ is not affiliated with them.
- The compatibility layer that starts the game on a PC is not a part of VINCØ. VINCØ is tested on [VODKA](https://github.com/skuza-oss/vodka) by skuza. Each layer belongs to its authors.
- No font is included. VINCØ draws with Segoe UI and Bahnschrift, which come with Windows.
- The name VINCØ and its logo are not covered by any licence on this page: see [LICENSE-EXPLAINED.md](LICENSE-EXPLAINED.md).

---

# Licence texts

## MIT licence

This text holds for each of the following, together with its own copyright line:

| Part | Copyright line |
|---|---|
| Lua | Copyright (C) 1994-2026 Lua.org, PUC-Rio. |
| miniz | Copyright 2013-2014 RAD Game Tools and Valve Software; Copyright 2010-2014 Rich Geldreich and Tenacious Software LLC. All Rights Reserved. |
| Kerosene, Riptide | Copyright (c) 2026 ACDevkit and the Kerosene contributors (https://github.com/ACDevkit/Kerosene, https://kerosene.gg) |
| gta6-hash-database | Copyright (c) 2026 NotHGM |
| street-names | Copyright (c) 2026 the Street Names authors |
| ViceHook (mission starts, colours of markers) | Copyright (c) 2026 Ethan Aldrich |

```
Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## BSD 2-Clause

MinHook, with the Hacker Disassembler Engine:

```
MinHook - The Minimalistic API Hooking Library for x64/x86
Copyright (C) 2009-2017 Tsuda Kageyu.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

================================================================================
Portions of this software are Copyright (c) 2008-2009, Vyacheslav Patkov.
================================================================================
Hacker Disassembler Engine 32 C
Copyright (c) 2008-2009, Vyacheslav Patkov.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

-------------------------------------------------------------------------------
Hacker Disassembler Engine 64 C
Copyright (c) 2008-2009, Vyacheslav Patkov.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

 1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
 2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## CC BY 4.0

Creative Commons Attribution 4.0 International: <https://creativecommons.org/licenses/by/4.0/>, full text:
<https://creativecommons.org/licenses/by/4.0/legalcode> (a copy is in `data/LICENSE-nativedb`). You may use, change and pass on this data, also for money, if you name
its authors, link the licence and say what you changed. The data comes as it is, without any warranty (section 5 of the licence).
