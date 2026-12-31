# Names on the world map

*ME › View › Names on the world map* writes the names of towns, districts, waters, motorways and streets on the map of the
pause menu, turned with their streets; the closer you zoom, the more of them. It is in testing and on from the
start. It works with one version of the game only (1.0.2.1); on any other the row is grey and says so.

The names come from plain text files in the folder `mods\VINCO\mapnames`. Anyone can change a name, add places or
translate them with a text editor or a spreadsheet. This page is for people who want to do that. No file of the game is
changed and no picture of the game's map is part of a pack: the menu draws the names over the map while it is open.

## Trying a pack

- Put your file into `mods\VINCO\mapnames`. The menu reads new and changed files within two seconds; nothing has
  to be started again. Leave the map open, change the file in your editor and go back to the game.
- *World map: names pack* uses all files together or one by itself. This choice is not kept over a restart; to leave a pack
  out for good, take its file out of the folder.
- *World map: what is named* shows everything, only places and waters, or only streets and motorways.
- A message says how many names were read and how many lines were left out. The log has it too, in a line with `map:`.
- The texts follow the menu's language (`name_de`, `name_es`, else `name`).

## Files

- `mods\VINCO\mapnames\<pack>.tsv`, UTF-8, columns separated by tabs. Lines that begin with `#` are remarks.
- The files are read in the order of their names. `10-leonida.tsv` is the pack that comes with the mod; name yours for
  example `50-my-names.tsv` so that it comes later.
- A later pack replaces **all** lines of the same `kind` and `name`. A name with `-` in front takes the name off the map.
- Leave `10-leonida.tsv` as it is, since an update replaces it. Your own file stays. At the update from 0.10.0 or older your own packs are copied into
  the new folder.
- A line that cannot be read is left out; the rest of the pack still works.
- At most 64 files of up to 4 MB each.

## Columns

The first line that is not a remark names the columns. Their order is free and unknown columns are ignored.

| Column | Needed | Meaning |
|---|---|---|
| `kind` | yes | `state`, `county`, `region`, `town`, `area`, `district`, `island`, `nature`, `water`, `route`, `street` |
| `x`, `y` | yes | the middle of the text in the game's metres, x to the east, y to the north |
| `name` | yes | the text, at most 120 bytes |
| `angle` | no | degrees, counter-clockwise from east, above -90 and up to 90. Used for `street`, and for `water` unless it is 0 |
| `size` | no | 1 (seen from far away) to 6 (only close up), 5 if left out |
| `room` | no | metres of straight space along the text. If the text would be longer, it waits until you zoom in. 0 or empty: no limit |
| `source` | no | where the line comes from. A `?` at the end marks an uncertain name |
| `label` | no | the game's own text label of the name as a hexadecimal number, used for markers in the game's language |
| `name_de`, `name_es`, ... | no | the text in another language. Empty: `name` is shown |

Size classes, for a picture 1080 pixels high:

| Class | Shown up to | Height | Used for |
|---|---|---|---|
| 1 | 80 m per pixel | 34 px | the state, the sea |
| 2 | 45 | 27 | counties, regions, the capital |
| 3 | 26 | 23 | towns, interstate motorways |
| 4 | 12 | 18 | areas, districts, large islands, bays, numbered roads |
| 5 | 4.5 | 15 | main streets, rivers |
| 6 | 2.2 | 13 | side streets |

States, counties and regions disappear again below 3 m per pixel. If two names would touch, the one with the smaller
class number stays; among streets, the one with more `room`.

Names fade out before they reach the tabs, the list at the left, the money and the key prompts of the game's page. Rows of the kind `county` and the
*Atlantic Ocean* are read but not drawn: the game writes them itself.

## Example

    kind	x	y	angle	size	name	name_de
    town	1200	340		3	My Harbour	Mein Hafen
    street	1310	402	-12.5	5	Old Mill Rd
    district	0	0			-Tequesta

This adds a harbour with a German name and a street, and takes one district off the map.

Where am I? The mod menu shows your coordinates; stand where the text should be and write them down.

## Printing the names on a map picture of your own

`tools/print_names.py` (Python 3 with Pillow) prints a pack onto any map picture that you have the right to use, for a poster
or a web map. It does not change the game.

    python -P -E tools/print_names.py --map map.png --cal map.json --names mapnames --lang de --out with-names.png

`map.json` says which pixel shows which place. Take three places or more, far apart and not on one line:

    {"points": [[-6460, 3770, 412, 603], [1655, 1110, 1370, 918], [-2545, -6030, 873, 1760]]}

Each entry is `[x, y, pixel to the right, pixel down]`. The script works out the scale, the turn and the shift, and says
how far off the places are. With more than 6 pixels it stops, as one of the places is then wrong. If you know the
numbers, `{"affine": [a, b, c, d, e, f]}` works too: right = a·x + b·y + c, down = d·x + e·y + f.

More switches: `--layer` (only the names, see-through), `--scale 1.5` (larger text), `--kinds town,street`,
`--all-sizes` (no zoom limits).

## Credits

The positions in `10-leonida.tsv` come from *GTA VI Landmarks Data* and *gtageolib* by gtadb.org and contributors,
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), <https://github.com/rolux/gtageolib>. We worked out the text
positions, angles and size classes from its shapes and roads. The text labels come from
[Street Names](https://github.com/DarthPotato/street-names) (MIT). If you pass on a changed copy of the pack, keep the
remarks at its top. The licence texts are in [NOTICE.md](../NOTICE.md).
