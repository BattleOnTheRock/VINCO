# Controls and menu

The keys, how the menu works, the mod library, and what *Lab* and *risky* mean.

## Controls

| Key | Mouse | |
|---|---|---|
| **F4** or **B** | | open / close the menu (closing gives the game its mouse and keyboard back). **B** is the second key, for keyboards without F keys or with F keys behind Fn; change it or set none in *SETTINGS › Menu › Keys for menu rows, second menu keys › Open / close menu* |
| | click | choose a group, tab or row; click a switch or a button of a row |
| | wheel, scroll bar | scroll lists |
| Num 8 / Num 2 | | move |
| Num 4 / Num 6 | value arrows | change a value |
| Num 5 | | select / run |
| Num 0 / Esc | | back |
| Page Up / Page Down | | previous / next group |
| Num 7 / Num 9 | | previous / next tab inside a group |
| Num . | | next control of a merged row (several buttons or values on one line); secondary action elsewhere |
| Num + | | pin the row to *Home* or take it off |
| Num - | | a key of its own for this row, which runs it while the menu is closed |
| Num * | | workspaces (launcher) |
| Num / | | search all rows |
| Insert | | reload the menu and all plugins, without a restart of the game |

**No numpad?** Every menu key has a second key: by default the arrow keys move and change values, Enter selects
and Backspace goes back. All of them can be changed on *SETTINGS › Menu › Keys for menu rows, second menu keys*. With the numpad keys, keep NumLock on.

**First start:** VINCØ shows its [licence](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md) once. The menu and the mods work as soon as you accept it.

## Using the menu

- **Where it works:** anywhere in story mode – on foot, in a vehicle, during missions and in the game's **pause
  menu**. When the game's frame counter stops (pause menu), VINCOHook keeps the menu running on the wall clock, so
  you can change settings while the game is paused.
- **The game keeps running** while the menu is open: opening it does not pause the game. The menu takes the mouse
  and keyboard while it is open (no mouse look, no game keys); **F4** closes it and gives both back.
- **Layout:** ten groups on the left (*Home*, *ME*, *INVENTORY*, *VEHICLE*, *TRAVEL*, *PEOPLE*, *WORLD*, *MODS*,
  *RESEARCH*, *SETTINGS*), the tabs of the group on top, the tab's sections as cards in two columns, and on the right a
  panel with the row's description, its state, chips for LAB, RISKY and a confirm step, and where the row used to be.
  Related rows share one line. *Home* shows what is on, your pinned rows (Num +) and the rows you used last.
- **Labs:** experimental rows are locked until *SETTINGS › Labs › Experimental features* is ON
  (see [Labs and risky rows](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/USING.md#labs-and-risky-rows)).
- **Settings are kept:** *SETTINGS › System › Saved settings › SAVE* stores every switch and choice; panel colours
  and *Keep Labs and spawning unlocked* are saved at once. The files (`VINCO_*.ini`) are in `mods\VINCO`.
- **Lua mods** can add their own pages and hotkeys; their hotkeys work while the menu is closed. The mods
  are in `mods\scripts`, one folder each. *MODS › Library* switches each mod on or off at once
  (kept in `VINCO_LuaMods.ini`).
- **Mod library (in testing, 2026-12-22):** *MODS › Library* shows every mod in one list: search (NUM /), categories,
  favourites, *Switched on* and *Problems*. The chosen mod's details are beside the list (what it is, what it needs, how
  it works, its first settings); opening it shows all its pages with their switches, values, keys and its log in one
  place. A bundle such as Better Life opens as areas with its parts, each part's settings beside it; *Every part by
  itself* lists the parts like mods. *Sets* switch several mods at once and say first what changes; *Check and tools*
  names failed mods, unmet needs and keys used twice, and writes a report without private paths. The two pages so far
  stay: *SETTINGS › Menu › Mod library › Classic* puts them back as tabs, at once. A calm colour set for the whole menu
  is new too: *SETTINGS › Menu › Menu skin › Slate*.
- **Built-in mods (in testing):** the release brings twenty-one Lua mods in `mods\scripts`, all **off** until you switch them on in
  *MODS › Library*. Twenty are single mods, the last is the bundle *Better Life* with a switch for each of its 49 parts. Each
  mod has its own panel (live status, settings, keys you can change) and a step-by-step guide on a card in the game that waits
  until you did each step (NUM . goes on). What each one does: [MODS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MODS.md). **All Lua mods are in testing**, so they may
  not work as described; please report what you see.
- **Studios:** *STUDIO* at the top of the menu opens five full-screen editors: vehicle, weapon, character with wardrobe, and the
  inspector for people, animals, props, vehicles and weapons.
- **A key for any row:** Num - on a row, then the key, also with Ctrl, Alt or Shift. Rows that ask first or can change your save
  are refused.
- **Language:** *SETTINGS › Menu › Language* – English, German or Spanish. Spanish was not proofread by a native speaker, and
  some messages are English only.

## Labs and risky rows

Rows marked **[Lab]** are experiments. They stay locked until *SETTINGS › Labs › Experimental features* is ON. Many of
them have not been confirmed in game yet; the description says what each row calls and what is known.

Rows that can change the rest of your playthrough are marked **risky**: money (wallet and bank), topping up food and drinks, story status and
relationships, mission timers and mission fail, map reveal, interior sets, becoming somebody else, the hulk form and the character
replacer, unlocking the uniform pieces in your wardrobe, registering a personal vehicle, the three police car rows (*Police look on this car*,
*Police car to keep* and *Make this police car mine*), fitting parts without the kit check, *Freeze world AI*, *Civil war* and the garage
rows (10 spots, copy and remove). A risky row has a red line under it, a red box in the inspector and a confirmation dialog. **Back up your save before you try them.** The garage rows copy the
save folder by themselves before they write.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
