# Controls and menu

The keys, how the menu works, the mod library, and what *Lab* and *risky* mean.

## Controls

| Key | Mouse | |
|---|---|---|
| **F4** or **B** | | open / close the menu (closing gives the game its mouse and keyboard back). **B** is the second key, for keyboards without F keys or with F keys behind Fn; change it or set none, and change F4 as well (one of the two always stays), in *SETTINGS › Menu › Keys for menu rows, second menu keys › Open / close menu* |
| | click | choose a group, tab or row; click a switch or a button of a row |
| | wheel, scroll bar | scroll lists |
| Num 8 / Num 2 | | move |
| Num 4 / Num 6 | value arrows | change a value |
| Num 5 | | select / run |
| Num 0 / Esc | | back |
| Page Up / Page Down | | previous / next group |
| Num 7 / Num 9 | | previous / next tab inside a group |
| Num . | | next control of a merged row (several buttons or values on one line); secondary action elsewhere |
| Num + | | pin the row to *HOME* or take it off |
| Num - | | a key of its own for this row, which runs it while the menu is closed |
| Num * | | workspaces (launcher) |
| Num / | | search all rows |
| Insert | | reload the menu and all plugins, without a restart of the game |

**No numpad?** Every menu key has a second key: by default the arrow keys move and change values, Enter selects
and Backspace goes back. All of them can be changed on *SETTINGS › Menu › Keys for menu rows, second menu keys*. With the numpad keys, keep NumLock on.

**The phone:** our apps open with their own key while you are on foot (*ME › View › Phone apps key*). Arrows or the mouse choose, Enter opens, Backspace goes back, **Q** and **E** turn the tabs, the wheel scrolls, Esc puts it away.

**First start:** VINCØ shows its [licence](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE.md) once. The menu and the mods work as soon as you accept it.

## Using the menu

- **Where it works:** anywhere in story mode – on foot, in a vehicle, during missions and in the game's **pause
  menu**. When the game's frame counter stops (pause menu), VINCOHook keeps the menu running on the wall clock, so
  you can change settings while the game is paused.
- **The game keeps running** while the menu is open: opening it does not pause the game. The menu takes the mouse
  and keyboard while it is open (no mouse look, no game keys); **F4** closes it and gives both back.
- **Layout:** ten groups as tabs at the top (*HOME*, *ME*, *INVENTORY*, *VEHICLE*, *TRAVEL*, *PEOPLE*, *WORLD*, *MODS*,
  *RESEARCH*, *SETTINGS*), on the left the pages of the group, below them the quick switch, the studios, the mini bar, the
  logger and Labs, in the middle the page's sections as cards in two columns, and on the right a
  panel with the row's description, its state, chips for LAB, RISKY and a confirm step, and where the row used to be.
  Related rows share one line. *HOME* shows what is on, your pinned rows (Num +) and the rows you used last.
- **Designs:** *SETTINGS › Designs* shows every design the displays can have. One click gives all of them the same, and below it you
  choose one by one: speedometer, navigation, crosshair, messages, the menu and the pause page. *Back to the designs I had* takes back
  what you changed since you opened the page. The setup has such a page, too: *How should it look?* (Tested outside the game only.)
- **Other looks:** *SETTINGS › Menu › Menu look*. *Modern* is the one described here. *Studio* and *Classic* have the groups on the
  left and the pages as tabs above the page. The look changes no function, no key and no saved setting.
- **Labs:** experimental rows are locked until *SETTINGS › Labs › Experimental features* is ON
  (see [Labs and risky rows](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/USING.md#labs-and-risky-rows)).
- **The setup before the game** asks what kind of game you want: *More to do*, *Chaos*, *Depth and role-play*, *Creator's Choice* or
  *Just the menu*. Life can also start from the beginning, without a home, a car, a licence or an account. Your game's own money, cars
  and homes stay as they are. It can show your keys on a picture, too.
- **What's new:** the button on the first page before the game opens a small window with the new things of this version, and a second tab with what is
  planned. Click a line to read more; the x or Esc closes the window and nothing else. After an update it comes once by itself, and until you have gone
  through the setup in the new version, a line on the first page asks you to: a click on it begins. (Tested outside the game only.)
- **Settings are kept:** *SETTINGS › System › Saved settings › SAVE* stores every switch and choice; panel colours
  and *Keep Labs and spawning unlocked* are saved at once. The files (`VINCO_*.ini`) are in `mods\VINCO`.
- **Lua mods** can add their own pages and hotkeys; their hotkeys work while the menu is closed. The mods
  are in `mods\scripts`, one folder each. *MODS › Library* switches each mod on or off at once
  (kept in `VINCO_LuaMods.ini`).
- **The mod manager (in testing, 2026-12-30):** *MODS › Library* has three columns. On the left the overview: all mods, what is
  switched on, favourites, problems and the categories. In the middle your mods, as a list or as cards, sorted by category, name,
  running or favourites, with a search (NUM /). On the right the chosen one: a picture, what it does, its switch and one button for its
  settings, which opens all its pages with their values, keys and its log. It also says what the mod needs, what it does more with and
  who needs it, each with a switch, and it asks before you switch off something others use.
- **On the left below the categories** are *Order of loading*, *Profiles*, *Made for other loaders* and *Check and tools*. *Better Life* opens as areas
  with its parts; *Every part by itself* lists the parts like mods. A mod shows its own picture when `preview.png` lies in its folder.
  *Classic view of this page* brings the page of before back.
- **Order, profiles and check:** *Order of loading* numbers the mods that are switched on: number 1 is loaded first, comes first in every tick and hears an event first. Drag a row, use the arrows, or click a number and type another one. It counts from the next loading, or at once with *Load again*. What a mod needs is always loaded before it; the row says so. *Back to the normal order of loading* sorts them by the names of their folders again. *Profiles* switch mods, parts and settings at once, say first what changes and can be undone; *Check and tools*
  names failed mods, unmet needs and keys used twice, and writes a report without private paths. The two pages so far
  stay: *SETTINGS › Menu › Mod library › Classic* puts them back as tabs, at once. A calm colour set for the whole menu
  is new too: *SETTINGS › Menu › Menu skin › Slate*.
- **Built-in mods (in testing):** this version brings thirty-three Lua mods in `mods\scripts`, all **off** until you switch them on in
  *MODS › Library*. Thirty-two are single mods, the last is the bundle *Better Life* with a switch for each of its 59 parts. Each
  mod has its own panel (live status, settings, keys you can change) and a step-by-step guide on a card in the game that waits
  until you did each step (NUM . goes on). What each one does: [MODS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/MODS.md). **All Lua mods are in testing**, so they may
  not work as described; please report what you see.
- **Studios:** *Studio* on the left of the menu (in the looks *Studio* and *Classic* at the top) opens five full-screen editors: vehicle, weapon, character with wardrobe, and the
  inspector for people, animals, props, vehicles and weapons.
- **A key for any row:** Num - on a row, then the key, also with Ctrl, Alt or Shift. Rows that ask first or can change your save
  are refused.
- **Language:** *SETTINGS › Menu › Language*: English, German or Spanish, and every other language for which you put a text file into the folder
  `lang`: [TRANSLATING.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/TRANSLATING.md). Spanish was not proofread by a native speaker, and some messages are English only.

## Larger things and where they are

The menu itself explains every row: choose it, and the panel on the right says what it does, what it needs and what is known. Num / searches
all rows by name. These take more than one step:

| What | Where | How |
|---|---|---|
| The guide of a mod | *MODS › Library › the mod › Open settings* | The guide lies on the mod's own page, with its keys and settings. A key without a letter is free: choose one there. |
| Auto-drive | *TRAVEL › Go to* | Set a waypoint on the map, then *Map waypoint › AUTO-DRIVE*. *Cruise around* drives anywhere. W or S gives you the wheel back. |
| Smooth driving with the keyboard | *VEHICLE › Handling* | Choose Light, Medium or Strong. Cars and motorbikes only. Off at first. |
| Fire modes | *INVENTORY › Weapons* | Switch *Fire modes* on, put the cursor on *Next fire mode* and give it a key with Num -. Each gun remembers its own. |
| Stickers on your car | *VEHICLE › Workshop* | Sit in the car, choose the place, go through the stickers with - and +. *Stickers: live picture* opens the studio. |
| List of places on the world map | *ME › View › Places on the world map › With our own list* | In the pause menu's map, click a kind to show or hide it. Needs *Better Life › Map markers*. |
| Shops, cash machines and other screens of our own | *ME › View › Screens of the mods* | One switch for all, one for each kind. *Shop windows* chooses how large they are. |
| Snow `[Lab]` | *WORLD › Time & weather* | Switch on *Labs*, then choose *Snow on the ground* and *Falling snow*. |
| A save put back | *SETTINGS › System › Saves* | The page lists the copies and says step by step how to put one back by hand. |
| Which mod crashes the game? | *SETTINGS › About* | The search switches half of the mods off, you play and answer whether it crashed, until one mod is left. |

## Labs and risky rows

Rows marked **[Lab]** are experiments. They stay locked until *SETTINGS › Labs › Experimental features* is ON. Many of
them have not been confirmed in game yet; the description says what each row calls and what is known.

**Play the story first.** Best to 100 %: some mods use places of the story, a home or an office for example, and that can get in the way of a
mission. The first page of the setup has a button that backs up your saves, and the setup makes that backup by itself before it changes
anything if you did not press it. The copies lie in VINCØ's own folder, with a note that says where they belong; the first one is never deleted.

Rows that can change the rest of your playthrough are marked **risky**: money (wallet and bank), topping up food and drinks, story status and
relationships, mission timers and mission fail, map reveal, interior sets, becoming somebody else, the hulk form and the character
replacer, unlocking the uniform pieces in your wardrobe, registering a personal vehicle, the three police car rows (*Police look on this car*,
*Police car to keep* and *Make this police car mine*), fitting parts without the kit check, *Freeze world AI*, *Civil war* and the garage
rows (10 spots, copy and remove). A risky row has a red line under it, a red box in the inspector and a confirmation dialog. **Back up your save before you try them.** The garage rows copy the
save folder by themselves before they write.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
