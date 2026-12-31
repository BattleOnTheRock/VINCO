# Mods that talk to each other

[← Examples](../README.md)

Tells other mods something, answers them, asks one of them for a place near you, and still has something to say when nobody answers. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\events`, then *MODS › Library › Reload all mods*.

**Test it:** `modtest examples <empty folder> events -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| tell all mods something | `hello`: `vh.emit` |
| answer one of them | `hello_back`, with `to` |
| check what comes from others | the first line of each `vh.on` |
| ask, and go on without an answer | `ask` and `done` |
| be loaded after another mod, if it is there | `load_after` in `mod/manifest.ini` |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
