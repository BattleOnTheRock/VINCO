# Runtime matrix

Where VINCØ runs: game build × layer × system, and how sure we are. Source: [`specs/runtime.toml`](https://github.com/BattleOnTheRock/VINCO/blob/main/specs/runtime.toml). Tried another combination? Please [open an issue](https://github.com/BattleOnTheRock/VINCO/issues) with the first lines of `VINCO/logs/VINCOHook_<date>.log`.

| Game build | Layer | System | Status | Since | VINCØ versions | Notes |
|---|---|---|---|---|---|---|
| 1.0.2.1 | VODKA 0.8.x | Windows 11 | ✅ confirmed | 2026-12-19 | 0.5.0 to 0.8.1, 1.0.0 | Main test setup since 2026-12-19. VODKA loads VINCOHook.dll, the only file of ours in the mods folder; VINCOHook starts VINCO/VINCO.asi. The hook that is new in 1.0.0 ran through the complete test on 2026-12-24. |
| 1.0.2.1 | VODKA | Linux (Wine / Proton) | ✅ confirmed | 2026-12-19 | 0.5.x | Through VODKA's own Linux guide; VINCO needs nothing extra. Any window of the game process counts as in front. |
| 1.0.2.1 | CNF-Larp | Windows 11 | ✅ confirmed | 2026-12-08 | 0.3.4 to 0.5.0 | The test setup until 2026-12-19; not tested first any more. |
| 1.0.2.1 | Other Larp forks | Windows | ❔ expected, not tested | – | – | Same loader as Larp; not tested. |
| 1.0.2.1 | VIctory | Windows | ❔ expected, not tested | – | – | Not tested. Needed is only that the layer loads VINCOHook.dll from its mods folder. |
| 1.0.2.1 | darner, foxhound and other VIctory forks | Windows | ❔ expected, not tested | – | – | VINCOHook finds the game image by its debug record; not tested. |
| any other build | any | any | ⛔ not supported | – | – | Natives still bind by id, so many rows may work; every row that reads or writes game memory checks the code first and stays off (menu/compat.h). |

Supported game builds are listed in one place in the source, `menu/compat.h`; SETTINGS › About shows whether the running build is one of them.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
