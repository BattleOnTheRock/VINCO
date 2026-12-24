# Parking

[← Examples](../README.md)

Keeps up to five cars by name, with their parts, and brings them back: to where they stood, or beside you when that is more than 100 m away, another car stands there, or so many cars are around you that the mod cannot tell. When there is no room on any side of you, it says so. A marker shows the car for 30 seconds. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\parking`, then *MODS › Library › Reload all mods*. *SETTINGS › Labs › experimental spawning* has to be on.

**Use it:** sit in a car, *Keep this car*, type a name. It stands on the page from now on.

**Test it:** `modtest examples <empty folder> parking -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

**What it cannot keep:** damage, dirt, what lies in the car, and whatever the game does not count as a part. The car you get is a copy, made by the mod and not owned by you: it is gone after a load, and when the mod is switched off. When the game does not tell all parts of a car, only the model is kept, and the message says so.

| You want to know how to ... | Look at |
|---|---|
| ask for a text | `keep`: `vh.ask_text`, and why everything is read before it |
| build a page from a list | `build`: `page:clear` and `page:link` |
| make a vehicle and put its parts on | `bring` and `fit` |
| wait without holding up the game | `bring`: `vh.after` with `vh.wait` |
| keep two cars out of one place | `taken` and `placeFor` |
| look again after a wait | `bring`, behind `vh.wait` |
| mark something on the map | `bring`: `vh.marker_add_for`, `unmark` |
| tell other mods something | `keep`: `vh.emit("parking_kept", ...)` |
| clean up at the end | `away` and `vh.on_stop` at the end of the file |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
