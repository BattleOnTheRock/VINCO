# Markers on the map

[← Examples](../README.md)

Keeps up to ten places with a name and shows them on the map in a colour of your choice. The part *Map markers* of Better Life can lead you to them. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\map-markers`, then *MODS › Library › Reload all mods*.

**Test it:** `modtest examples <empty folder> map-markers -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| put a marker on the map and change it | `Show` |
| ask for a name | `keep`: `vh.ask_text` |
| have a page that grows with a list | `build` |
| offer places to other mods | `tell`, and `places_ask` |
| be there again after a load | `player_spawned` |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
