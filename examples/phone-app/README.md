# An app on the phone

[← Examples](../README.md)

A shopping list as an app beside the others on the phone, with a second page, a question before everything is deleted and a number on the tile. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\phone-app`, then *MODS › Library › Reload all mods*.

**Test it:** `modtest examples <empty folder> phone-app -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| add an app | `vh.phone_app` |
| make several pages | `PAGES`, and `open` in an item |
| ask before something is lost | `confirm` and `danger` |
| put a number on the tile | `save`: `vh.phone_badge` |
| keep a list over a restart | `vh.store` in `save` |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
