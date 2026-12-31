# Settings and profile

[← Examples](../README.md)

Every kind of setting in one short list: switch, number, choice, text, key, colour and heading, with rows that show only when they matter. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\settings`, then *MODS › Library › Reload all mods*.

**Test it:** `modtest examples <empty folder> settings -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| describe a page of settings | `vh.settings` |
| show a row only when another is on | `when` |
| use a value | `cfg.name`, everywhere in the file |
| hear about a change | `changed` |
| keep a switch out of the player's profiles | `rows`: `page:no_profile()` behind it |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
