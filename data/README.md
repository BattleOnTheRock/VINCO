# Data

Lists that the tools read. Nothing in this folder goes into the package; what the menu needs is made from it and lies in `menu/` or beside
the menu. Each file keeps the licence of its source, whose text stands in `NOTICE.md`.

| File | What | Source and licence | Changed |
|---|---|---|---|
| `natives-1794606036.json` | the natives of the game | GTA VI NativeDB 0.6.0 by modpapi and its contributors, CC BY 4.0 (`LICENSE-nativedb`) | no |
| `natives-compat-1794606036.json` | older names of natives | from earlier versions of the same database, CC BY 4.0 | list made by us |
| `natives-corrections.tsv` | types and names we know better than the database | ours, CC BY 4.0, so that the database can take them over | - |
| `names/weapons.tsv` | the weapons of the game: item, name, class | [gta6-hash-database](https://github.com/NotHGM/gta6-hash-database) by NotHGM, commit `66a512b7`, MIT | only weapons, a plain word for the class |
| `maps/geocoding.json` | the counties, towns and districts of the map as shapes | "GTA VI Landmarks Data" by gtadb.org and its contributors, [gtageolib](https://github.com/rolux/gtageolib) 0.4.1, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). SHA-256 `180bef04ce01665dc3cc2774c646342b870ad25c2c3d793cb399dfda6363dc1d` | no |
| `reference/nothgm/vehicles.tsv` | the names of the vehicles as the game shows them | gta6-hash-database, commit `66a512b7`, MIT (`reference/nothgm/LICENSE`) | line ends only |
| `reference/verified_in_game.tsv` | names whose key our own logger has read in the game | ours | - |

## Which tool makes what

| Tool | Writes | Reads |
|---|---|---|
| `tools/model_names.py` | `VINCO_ModelNames.tsv` | the lists below, `reference/nothgm/vehicles.tsv`, `tools/model_groups.tsv`, `tools/names_seen.txt`, `VINCO_BaseCatalog.tsv` |
| `tools/make_base_catalog.py` | `VINCO_BaseCatalog.tsv` | what the menu has collected in the running game |
| `tools/make_clothes_words.py` | `menu/clothes_words.h` | gta6-hash-database |
| `tools/make_stand_in_names.py` | `VINCO_Clothing.tsv`, `VINCO_Workshop.tsv` | gta6-hash-database; what that does not name keeps the words it has in the file |
| `tools/make_regions.py` | `menu/region_data.h` | `maps/geocoding.json` |
| `tools/make_lists.py` | `menu/landmarks.h`, `menu/mission_starts.h`, `menu/weaponlist.h` | `places.txt` of the mod part *Map markers*, `names/weapons.tsv`; the mission starts only get their form there |
| `tools/map_places.py` | `places.txt` and `finds.txt` of the mod part *Map markers* | the two open maps their heads name, not in this folder |
| `tools/bag_food.py` | `menu/bag_food.h`, `signs.txt` of the mod part *Inventory* | nothing: the symbols are drawn in it, the list of goods stands in it |
| `tools/draw_goods.py`, then `tools/append_thumbs.py --goods` | `thumbs/goods_*.png`, the rows `goods` of `VINCO_Thumbs.tsv` | `tools/goods_pictures.tsv`: the goods and where the picture of each comes from; the names are from `items.txt` of Kerosene 0.13.5 (SHA-256 `8cd74dd750bc786235024fd1902bd3d5a24d51642afaa5d10959b3deb6002493`) |
| `tools/gen_street_names.py` | `menu/street_data.h` | `src/streets.inc` of [street-names](https://github.com/DarthPotato/street-names) 0.7.0, MIT, not in this folder |
| `tools/gen_interior_sets.py` | `menu/interior_sets_data.h` | `interiors.json` of [vi-data](https://github.com/ragetools/vi-data), commit `83e3ab27`, no licence stated, so not in this folder |

Each of them has `--check`, except `make_base_catalog.py`, `map_places.py` and `append_thumbs.py` (its result is checked by `tests/thumb_atlas_files_test.py`): it writes nothing and fails when the file is not what the tool would write.
`tests/open_data_test.py` runs it for everything whose source lies here. Mission starts, roads and interiors have no source here: the test keeps a
checksum of each, so that no position and no name changes unnoticed. Who changes one on purpose puts the new checksum there.

`tools/make_base_catalog.py --mods <folder>` adds what a menu has found to the library that is there. It never takes a model away.

## Lists that are downloaded by hand

They are too large for the source. Put them into a folder of their own, named as here, and give it to the test with
`python -I tests/open_data_test.py . --lists <folder>`.

| Folder | From | SHA-256 |
|---|---|---|
| `hash-database/` | gta6-hash-database, commit `66a512b7`, MIT. Only names with the mark `game-files` are used: its maker says that the lists behind some other marks have no licence | the commit |
| `kerosene-data/peds.txt` | [Kerosene](https://github.com/ACDevkit/Kerosene) 0.13.5, folder `data`, MIT | `b5075da6400b4720447a6699a33bcc5d332b99f4fcd8a67b4a5af62a81a35a15` |
| `kerosene-data/objects.txt` | the same | `0d6e562de7684139fcb641f9cc7d1ddd0be3aa632b7a034b3559f89c3a580a31` |
| `kerosene-data/vehicles.txt` | the same | `a4ad3f30db9c2e1c17785240ef9f0cff64eccf00340d16e25de1fdf6a396e8e9` |
| `riptide-data/props.txt` | Riptide 1.16.2, folder `data`, a fork of Kerosene, MIT | `008c4f3fcd250ba05e2ecf7b548f8ad23df40311dd57647544f2aaa7e7bcf4dd` |

A newer version of a list changes the result. Look at what changes before it goes in:

- `make_clothes_words.py --index <new version> --old menu/clothes_words.h` writes nothing. With `--old VINCO_Clothing.tsv` it says how many of those pieces the words fit.
- `make_lists.py <a folder of your own> --old menu/weaponlist.h` and `model_names.py ... --out <a file of your own> --old VINCO_ModelNames.tsv` write there and compare.
- The other tools write to a file of your own, too; compare that with the present one.
