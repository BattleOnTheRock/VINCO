# Known issues

**Known not to work**

| Row or idea | State |
|---|---|
| Weapon damage multiplier | no effect in game; a second Lab row tries another native, its effect is unknown |
| Radio station select | removed: no working native found |
| Snow | removed 2026-12-20: build 1.0.2.1 draws hail instead of snow |
| Hiding the game's HUD (health, stamina, minimap) | this build has no DISPLAY_HUD, DISPLAY_RADAR or HIDE_HUD_COMPONENT native; the minimap override had no visible effect and the minimap's own layouts only change its zoom |
| Character height | no native known; shown as unavailable |
| Night vision [Lab] | the game's own night vision effect does not start in this build (the game reports it off at once); *Vision filter › Tactical night vision* gives the look |

**Work in progress**

| Item | State |
|---|---|
| Garage expander (more cars than spots) | *Garage copy › COPY* is confirmed in game (2026-12-17, kept after saving and loading); *All garages: 10 spots* and *Garage copy › REMOVE* are Lab rows waiting for their in-game test ([docs/GARAGE-RESEARCH.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/GARAGE-RESEARCH.md)) |
| Auto-rob and auto-sell vehicles | planned; needs a native trace of a robbery and a sale done by hand |
| Bone aim | planned, not started |
| Other compatibility layers | VODKA is the test layer since 2026-12-19 (CNF-Larp up to 0.5.0); Linux works through Wine / Proton with VODKA; other layers are not tested |
| Minimal second design | built 2026-12-16: *SETTINGS › Menu › Panel style › Mini bar (left)*, a small bar with 48 functions in six tabs; optional, the full screen stays the default; both designs switch at once while the menu is open |
| Online lock | planned (fair play): a module that blocks every menu function as soon as the game is in an online session |

**Done since 0.9.0** (were listed here as planned): the **update check** (opt-in, *SETTINGS › System › Updates*; see
[Privacy and safety](https://github.com/BattleOnTheRock/VINCO#privacy-and-safety)) and the **bug tracker** – [issue forms](https://github.com/BattleOnTheRock/VINCO/issues/new/choose)
for bugs, ideas, Lua mods and beta results, with labels by area and maturity. The [roadmap](https://github.com/BattleOnTheRock/VINCO/blob/main/ROADMAP.md) lists everything done.

**Not yet confirmed in game** (rows that work in theory and need testers): top speed with engine power, the reworked riot
and Civil war, Prop sweep, the garage experiment, Freeze mission timers, Freeze world AI, the character replacer and
Survives heavy explosions (the first version had no effect; reworked). Overall 42 rows are Lab rows and 58 rows record an
in-game confirmation; [docs/FEATURES.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/FEATURES.md) shows the state of each row. Reports with the log lines are very welcome.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
