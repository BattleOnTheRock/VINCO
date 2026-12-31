# A job on the job board

[← Examples](../README.md)

A parcel, a road and five minutes. The errand stands on the job board of *Better Life*, in its planner and in the news, and has a row of its own for everybody without them. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\board-job`, then *MODS › Library › Reload all mods*.

**Test it:** `modtest examples <empty folder> board-job -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| put a job on the board | the answer to `job_ask`, and `job_take` |
| tell everybody how it went | `over`: `job_over` |
| show time and distance at the top | `vh.task_line` in `vh.every` |
| show metres or miles as the player likes | `vh.units` |
| work without pay when the player refused `cash` | `over` |

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
