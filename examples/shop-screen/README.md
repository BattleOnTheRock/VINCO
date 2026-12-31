# Fruit stall

[← Examples](../README.md)

A small shop with a screen of its own: goods in two groups, a stepper on each, a basket, paying and a receipt. **Untested in the game.**

**Put it in:** copy the folder `mod` to `mods\scripts\shop-screen`, then *MODS › Library › Reload all mods*.

**Use it:** close the menu and press F11. Arrows, mouse or pad choose, plus and minus change how many, Esc leaves. What you pay comes out of your wallet; the fruit is only a number on the mod's page.
With *Over the game's shops too* it lies over every shop menu of the game as well.

**Test it:** `modtest examples <empty folder> shop-screen -v`, see [docs/mod-tests.md](../../docs/mod-tests.md).

| You want to know how to ... | Look at |
|---|---|
| make a screen and open it | `vh.screen` and `open` |
| lay it over a shop of the game | `over = "shop_menu"` and `vh.on("game_screen", ...)` |
| let the player choose how many | `view`: `count`, `most`, `on_count` |
| add up a basket and take the money | `sum` and `pay` |
| say no with a reason | `pay`: `return false, why` |
| show a receipt until it is put away | `receipt` |
| clean up when the screen goes | `closed` |

Another look is one word: `case`, `mirror`, `machine` or `counter` instead of `shelf`, see [Screens](../../docs/lua-api.md#screens).

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
