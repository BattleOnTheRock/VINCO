# Small mission

[← Examples](../README.md)

An example of a mission of your own, about 50 lines of Lua: somebody asks you for an errand, you go to a place in time, and it
pays. **Untested in the game.**

1. Copy the folder `mod` to `mods\scripts\small-mission`.
2. Switch on *Better Life* and its part *Conversations*, which plays the talking.
3. *MODS > Small mission > Ask the nearest person for work*, then close the menu.

The mod sends the conversation as a list of steps with the event `dialogue` and waits for `dialogue_over`. New sentences are
shown as text; the lines you hear are the ones the game has recorded. How steps are written:
[docs/lua-api.md](../../docs/lua-api.md#conversations-for-missions-of-your-own).

**Test it:** `modtest examples <empty folder> small-mission -v`, see [docs/mod-tests.md](../../docs/mod-tests.md). *Conversations* is not needed for that.

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
