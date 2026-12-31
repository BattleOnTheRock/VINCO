# Discovery Logger

[← VINCØ](../README.md)

Writes down which vehicles, people, animals and props you meet in the game, and fills the libraries of the menu with them. The state of every row is in
[FEATURES.md](FEATURES.md#research). All files named here are in `mods\VINCO`.

## OFF/ON and performance

- The logger starts **OFF**.
- When OFF, `scanDiscovery` returns before making any game-native calls. The worker is idle except
  for explicit flush, name-map reload, or stop.
- When ON, scanning runs on VINCØ's existing game-script fiber; disk I/O remains on the catalogue
  worker thread at below-normal priority.
- Scan intervals are 1, 2, 5, 10 or 30 seconds; default is 5 seconds.
- Each scan offers 48 entry slots per nearby native (unchanged). It also looks at the current vehicle
  and the aimed entity. The guard-page buffer is allocated once; no per-scan allocation.
- Scan duration is measured in microseconds and shown in the Logger page and the status rail.
- Library snapshots and filter lists are built on page open or explicit Refresh; they are not
  re-created every render frame. Search/filter result indices are cached and rebuilt only when the
  query/filter changes.
- New observations are appended to JSONL. The full TSV catalogue is saved periodically, and on OFF,
  explicit flush or shutdown. OFF drains pending writes and then leaves the worker idle.

## Pipeline

1. **Entity Discovery** – `GET_PED_NEARBY_PEDS(player, buffer, -1)`, `GET_PED_NEARBY_VEHICLES(player, buffer)`,
   the current vehicle and the aimed-at entity. The player is **no longer observed on its own**.
2. **Entity Validation** – `DOES_ENTITY_EXIST`, the type the native must return, distance to the player
   (default 250 m, configurable), player detection (`PLAYER_PED_ID`, the other protagonist,
   `IS_PED_A_PLAYER`). Players are counted as *Player* and never become candidates.
3. **Model Identification** – `GET_ENTITY_MODEL`, the full 64-bit key. Unknown models stay
   `Unresolved model 0x…`. Player model keys are blocked for NPC/animal.
4. **Candidate Collection** – `candidate_store.{h,cpp}`; persisted to `VINCO_Candidates.tsv`.
5. **Candidate Scoring** – status New → Observed → Repeated → Validated by distinct scan passes and
   distinct individuals (thresholds in the Logger page); a key seen in two categories is a conflict
   and cannot validate.
6. **Library Import** – only by the user on the *Candidates* page (one, or all validated in the
   current category filter). Existing library entries are never modified; models already in a library
   only get their sighting counter updated by later scans.

## Nearby-native diagnostics

The buffer layout of the nearby natives is **not verified** for build 1794606036. The scanner now:

- calls them in the raw form of the hook, so that the return cells and the code of a fault are visible;
- uses one page between two `PAGE_NOACCESS` guard pages, so a wrong-layout write cannot corrupt
  memory (it faults and is reported);
- compares every cell before/after the call and shows header cells, changed cells, writes past the
  capacity, decoded entries, valid handles, valid types, players/NPCs/animals, duplicates, new model
  keys and errors in the **Discovery Logger page**, plus a one-line verdict per native, e.g.
  *"native returned NO candidates: buffer untouched"* – never "the player is the only NPC".
- **Run nearby-native layout probe** calls each native three times (zero / canary / canary header-1)
  and validates the result read as H2/S2 (the default) and as H1/S2 (GTA V style). The layout is
  switched only by the user (**Nearby buffer layout**), never automatically.

Diagnostics go to `logs\VINCO_Discovery_<date>_<time>.log` (worker thread, rotated at 1 MB, one old generation
kept): first scan, every 60th, every verdict change, and raw cells every 5 s while **Raw native
diagnostics** is ON. The discovery journal `VINCO_Discoveries.jsonl` is rotated to
`VINCO_Discoveries.1.jsonl` at 2 MB, right after a successful catalogue snapshot.

**Props are not a full environment scan.** There is no verified object-pool iterator or nearby-object
native; props come from the aimed-at entity only. No pool offsets or memory walks are used.

## IDs and model names

`GET_ENTITY_MODEL` supplies a 64-bit model key. The catalogue stores it with
`model_id_kind=spawn_key64` and 16 hexadecimal digits. Legacy `native_hash32` rows remain separately
readable and are never silently widened into spawn keys.

The name map is `VINCO_ModelNames.tsv` in `mods\VINCO`:

```text
entity_type<TAB>model_id_kind<TAB>model_hash<TAB>model_name
vehicle<TAB>spawn_key64<TAB>0x0123456789ABCDEF<TAB>Example vehicle
ped<TAB>spawn_key64<TAB>0x0123456789ABCDEF<TAB>Example pedestrian
object<TAB>spawn_key64<TAB>0x0123456789ABCDEF<TAB>Example prop
```

There is no verified reverse native that converts an arbitrary model hash into its string model
name, so the plugin does not invent a name. The list that comes with VINCØ is made by `tools/model_names.py` from open lists with a licence
([credits and licences](../NOTICE.md)): 21,674 names. The spawn key is computed from the model **name** (MurmurHash3 x64_128, seed 0, low 64 bits,
lower-case name), never widened from a 32-bit hash. So a wrong name cannot get in under a right key. That this is the key the game uses was checked against models seen
in the running game on build 1794606036; `tests/model_names_test.py` holds some of those keys. Of the 3,234 models of the base library, 91 have no name in any
list. They keep their key as name; you can name them yourself in the library.

### Picture atlas

The libraries' pictures come from one atlas: `VINCO_Thumbs.tsv` (the index) and the picture pages in
`thumbs/`. Both ship with the repository and are installed into `mods\VINCO`. The pictures belong to their makers and are not under VINCØ's licence: [NOTICE.md](../NOTICE.md). The
SHA-256 of every page is in `LIBRARY-SHA256SUMS.txt`. Current state: 325 vehicles, 296 animals,
2,060 peds, 18,786 props, 70 weapons and 4,709 clothing items on 927 pages.

Rules for a tile (checked by `tools/build_thumb_atlas.py`, nothing is guessed):

- the picture must be the model's own preview (a catalogue shot or a render of that model), not cover art, a map
  or another model;
- the model's key must be verified: JOAAT(model name) must equal the entry's hash, and the name dictionary must
  list the model with the right type;
- weapons use the 32-bit hash of their name (never widened);
- player models (cs_jason, cs_lucia, player_*) never get a tile;
- street people are assembled from wardrobe pieces and have no model name, so they get no tile.

Tiles are sorted by class and name, so a filtered list touches few pages. The menu decodes a page only when a
visible row needs it and keeps at most 12 pages in memory. `tests/thumb_atlas_files_test.py` checks the index,
the keys and the page sizes.

Rebuilding the atlas needs the crawler caches the pictures were taken from (six.mics.dev and gta6.house for
models, viced.gg and gtafits.com for clothing). They are not part of this repository; the shipped atlas is the
result. With the caches present:

```powershell
python -I tools\build_thumb_atlas.py --archive <gta6.house cache> --explorer <six.mics.dev cache> `
  --index <six.mics.dev index cache> --clothing-map <clothing picture map> --out package\bin
```

Single pictures, such as the renders of gta6.gg, are added or exchanged with `tools/append_thumbs.py`; the other pages stay as they are.
The pages of the goods (`thumbs/goods_*`) are made after `tools/goods_pictures.tsv`: `tools/draw_goods.py --out <folder>` draws our own pictures, `tools/append_thumbs.py --goods <folder>`
puts them together with copies of the tiles the table names.

Pillow with WebP support is needed (`python -m pip install pillow`).

### Import an exact name table

`tools/import_model_names.py` accepts TSV sources that provide a full 64-bit `mm3_lo64`,
`spawn_key64`, `model_key64` or `model_hash64` column plus a model name. It rejects 32-bit JOAAT-only
hashes. The name source must document that the 64-bit value matches the model key returned by this
game build; do not merge GTA V keys or unrelated hash algorithms.

```powershell
python tools/import_model_names.py `
  --vehicles path\to\vehicles.tsv `
  --peds path\to\ped_models.tsv `
  --props path\to\prop_models.tsv `
  --out my-names.tsv
```

Copy the resulting file into `mods\VINCO` as `VINCO_ModelNames.tsv`. Then open the menu and
use **Discovery Logger → Reload model-name dictionary**. Existing fallback records with exact keys
are upgraded and queued for persistence. The importer skips ambiguous duplicate keys and reports
them rather than arbitrarily selecting one name.

Vehicle/Ped mapping sources may have partial coverage. Prop mappings require a dataset that includes
exact 64-bit model keys. A catalogue is only fully named to the extent that the supplied source
covers the models actually observed in game.

## Files in `mods\VINCO`

- `VINCO_Discoveries.jsonl`: append-only discovery/name-resolution events.
- `VINCO_Candidates.tsv`: candidate list with status, passes, sightings, individuals, conflicts, notes.
- `logs\VINCO_Discovery_<date>_<time>.log`: scan diagnostics, rotated.
- `VINCO_Catalog.tsv`: latest snapshot, including entity type, key kind, full key, model name,
  source, first/last timestamps and observation count.
- `VINCO_BaseCatalog.tsv` (comes with the download, only read): the library everybody starts with. A model of it that you have
  not seen yourself yet has no time and no count, and is not written into your own catalogue.
- `VINCO_ModelNames.tsv`: the exact-name dictionary, from the download or from the importer.
- `VINCO_UserNames.tsv`: names you gave yourself.

The JSONL journal is replayed after the TSV snapshot at startup, recovering discoveries not yet
included in the latest snapshot.

## Worker lifetime

When the menu ends (a reload with Insert, or the end of its script) it turns the mouse mode off, asks for a last save, waits for the worker and deletes the
logger, before its DLL is unloaded and outside `DllMain`. A last save that failed is reported in `logs\VINCOHook_<date>_<time>.log`.
