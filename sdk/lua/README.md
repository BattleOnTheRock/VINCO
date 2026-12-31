# SDK for Lua mods

[← How to write a mod](../../docs/lua-api.md)

Everything for writing a mod outside the game. You need a text editor; for the tests also a build of VINCØ ([BUILDING.md](../../docs/BUILDING.md)).

| | |
|---|---|
| [templates/mod](templates/mod) | the smallest start: a page, a button, a manifest |
| [templates/mod-with-test](templates/mod-with-test) | with settings, a permission the player may refuse, and a test |
| [templates/bundle](templates/bundle) | a mod in two parts |
| [../../examples](../../examples/README.md) | twelve small finished mods, each showing one thing |
| [Every function](../../docs/lua-reference.md) | arguments, answers, permissions, errors, an example each |
| `reference.txt` | where those examples come from. `tools/lua_docs.py` makes the page out of it |

## Start a mod

1. Copy the folder of a template and give it the name of your mod.
2. Write your `id`, `name` and `author` into `mod/manifest.ini`.
3. **Editor:** with [Visual Studio Code](https://code.visualstudio.com) and the extension *Lua* by sumneko, put the path of the source of VINCØ into `.luarc.json`. It completes every function and native then, shows what it does and marks mistakes.
   The file it reads, `examples/vinco-api.lua`, is written by `python -I tools/natives.py stubs` out of the menu's own table of functions; a test looks after it.
4. **In the game:** copy the folder `mod` to `mods\scripts\<your id>`, then *MODS › Library › Reload all mods*. With *Live reload* on the page *Lua scripts* it runs anew each time you save.
5. **Without the game:** `build\Release\modtest.exe <folder with your mods> <empty folder> <your mod> -v` ([mod-tests.md](../../docs/mod-tests.md)).
6. **For others:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools\pack-mod.ps1 <folder of your mod>` checks it, runs its test and makes the zip. Nothing is sent anywhere.

## The test program alone

`modtest.exe` is one file that needs nothing but Windows, but there is no download of it yet. What is still missing for that:

- the notices of what is in it (Lua, the names of the NativeDB) have to lie beside it;
- its stand-in world knows the natives our own mods use, all others answer 0. A list of them belongs to it, so that an author knows what a green test says;
- somebody has to try it on a computer that has never built VINCØ.

Until then you build it: `cmake --build build --config Release --target modtest`.

The templates have the licence of VINCØ like the examples, and so has a mod you make out of one: [LICENSE-EXPLAINED.md](../../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
