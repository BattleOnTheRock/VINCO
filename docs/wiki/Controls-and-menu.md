# Controls and menu

## Controls
| Key | Mouse | |
|---|---|---|
| **F4** or **B** | | open / close the menu (closing gives the game its mouse and keyboard back). **B** is the second key, for keyboards without F keys or with F keys behind Fn; change it or set none in *SETTINGS › Menu › Second key of each menu key › Open / close menu* |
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
| Num * | | workspaces (launcher) |
| Num / | | search all rows |
| `` ` `` (left of 1) | | native console |
| Insert | | reload all plugins |

**No numpad?** Every menu key has a second key: by default the arrow keys move and change values, Enter selects
and Backspace goes back. All of them can be changed on *SETTINGS › Menu › Second key of each menu key*. With the numpad keys, keep NumLock on.

## Using the menu
- **Where it works:** anywhere in story mode – on foot, in a vehicle, during missions and in the game's **pause
  menu**. When the game's frame counter stops (pause menu), ViceHook keeps the menu running on the wall clock, so
  you can change settings while the game is paused.
- **The game keeps running** while the menu is open: opening it does not pause the game. The menu takes the mouse
  and keyboard while it is open (no mouse look, no game keys); **F4** closes it and gives both back.
- **Layout:** ten groups on the left (*Home*, *ME*, *INVENTORY*, *VEHICLE*, *TRAVEL*, *PEOPLE*, *WORLD*, *MODS*,
  *RESEARCH*, *SETTINGS*), the tabs of the group on top, the tab's sections as cards in two columns, and on the right a
  panel with the row's description, its state, chips for LAB, RISKY and a confirm step, and where the row used to be.
  Related rows share one line. *Home* shows what is on, your pinned rows (Num +) and the rows you used last.
- **Labs:** experimental rows are locked until *SETTINGS › Labs › Experimental features* is ON
  (see [Labs and risky rows](https://github.com/BattleOnTheRock/VINCO#labs-and-risky-rows)).
- **Settings are kept:** *SETTINGS › System › Saved settings › SAVE* stores every switch and choice; panel colours
  and *Keep Labs and spawning unlocked* are saved at once. The files (`ViceMenu_*.ini`) sit beside the menu.
- **Lua mods** can add their own pages and hotkeys; their hotkeys work while the menu is closed. *MODS › Built-in* and
  *MODS › Lua scripts* switch each mod on or off at once (kept in `ViceMenu_LuaMods.ini`).
- **Built-in mods (in testing):** the release brings nineteen Lua mods in `mods\scripts`, all **off** until you switch them on in
  *MODS › Built-in*: **Partner** (a companion who follows, waits, attacks or holds the person you aimed at; an
  emergency call; self-defence; saved vehicle spots; numpad keys; needs experimental spawning), **Map markers** (up to
  20 markers on the map, kept between sessions; ViceHook 0.16's example), **Sleep** (skip hours anywhere, wake up
  healed), **Pet dog** (eight breeds; heel, stay, guard, rides along), **Courier jobs** (deliver to your waypoint in
  time, paid by distance), **Bounty** ($250 a star for losing the police), **Buy a home** (four homes at street level or
  any spot of your own, bought with your wallet's cash; rest, go home, sell), **Cruise control** (with a speed limiter), **Police duty** (callouts nearby:
  make running or armed suspects give up and cuff them), **Taxi fares** (pick up a passenger, drive them where they
  ask, tips for speed), **Speed records** (top speed, 0-100 kph, jumps) and **Route arrows** (the GPS route as glowing
  3D arrows on the road ahead, the next turn brighter; the whole way or only near turns), and, experimental, **Sandbox guns** (ragdoll, freeze and gravity gun) and **Threat arrows** (arrows at the screen's edge to people fighting you out of sight). Since 2026-12-20 also **Photo mode** (one key stops the world, hides everything VINCØ draws and starts the free camera; again puts it all back), **Train driver** (set a train's speed, stop at stations or run through, whistle, an indestructible train), **Street race** (record your own track, race it through 3D-arrow checkpoints, best time and splits per track, laps on a loop), **World events** (eight small events with the people already in the street: a purse snatcher, a broken-down car, a street fight, road rage, a mugger, a hitchhiker, a car thief, a lost wallet; small rewards) and **Hardcore** (the realism wishes in one mod: slow or no healing, more damage, limping, short breath, deadly headshots, shot cars stall instead of exploding, hospital bills, a seatbelt, police that remember your car, speeding fines; levels Realistic and Hardcore or each part on its own). Each mod has a card on *MODS › Built-in*
  with its switch, its page and a short guide in the game's hint box (NUM . shows the next step at once). **All Lua mods are in testing:** the menu's
  interfaces they use are not confirmed in game yet, so they may not work as described; please report what you see. See
  [docs/lua-api.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md).

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
