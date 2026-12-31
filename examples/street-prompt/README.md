# A prompt with a person

[← Examples](../README.md)

Stand beside somebody, press the key you see, and give them something. The prompt comes and goes with the person. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\street-prompt`, then *MODS › Library › Reload all mods*.

**Test it:** `modtest examples <empty folder> street-prompt -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| show one key beside a person | `vh.prompt` |
| take it away in time | `away`, and `vh.every` |
| do it only once for each person | `given`, with `tostring(ped)` |
| let somebody say a line | `give`: `vh.say` |
| stay out of missions and the story | the first lines of `vh.every` |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
