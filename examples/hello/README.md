# Hello

[← Examples](../README.md)

The smallest mod that does something you can see, as a start for your own. A button and a key say hello, a counter counts how often and still knows it after a new start, and two settings change how it behaves.

**Make your own out of it:**

1. Copy the folder `hello` and give it your mod's name.
2. Write `id`, `name`, `version` and your name into `mod/manifest.ini`.
3. Write `mod/main.lua`. [docs/lua-api.md](../../docs/lua-api.md) has every function.
4. Write `mod/test.lua` and run it without the game: [docs/mod-tests.md](../../docs/mod-tests.md).
5. Pack it for others with `tools\pack-mod.ps1 <your folder>`, or copy `mod` to `mods\scripts\<your id>` and choose *Reload all mods* in *MODS › Library*.

**When what runs.** `main.lua` runs once, when the mod is loaded. The functions of rows and keys run when somebody uses them, those of `vh.after` when their time has come. What you give to `vh.on_frame` would run in every picture; this mod does not need it.

**When something goes wrong,** only this mod is turned off. The menu and the log name the file and the line.

**What a mod may not do:** touch files outside its own folder, start programs, use the network. What it saved with `vh.store` stays when you put in a new version, as long as `store.json` is not in your download; the packer leaves it out.

Part of VINCØ, [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of it has the same licence: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
