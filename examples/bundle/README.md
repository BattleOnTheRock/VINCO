# A bundle

[← Examples](../README.md)

Two small parts in one mod: the time you have been playing, and dice. Each can be switched on and off by itself, has its own page and its own test. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\bundle`, then *MODS › Library › Reload all mods*.

**Test it:** `modtest examples <empty folder> bundle -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| list the parts | `main.lua` |
| write a part | `mod/parts/clock/main.lua`: a mod like any other |
| give a part settings | `mod/parts/dice/main.lua`: `vh.settings` |
| test a part | `mod/parts/dice/test.lua` |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
