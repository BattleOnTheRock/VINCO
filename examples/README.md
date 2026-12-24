# Examples for Lua mods

[← VINCØ](../README.md) · [How to write a mod, and every function](../docs/lua-api.md)

| Example | What it shows |
|---|---|
| [hello](hello/README.md) | the smallest mod that does something you can see. Copy it as a start for your own |
| [parking](parking/README.md) | keeps up to five cars by name and brings them back: natives, spawning, a marker, waiting |
| [small-mission](small-mission/README.md) | somebody asks you for an errand: a conversation, a job against the clock, pay |

Each has a folder `mod`, which is what goes to `mods\scripts`, and in it a `test.lua` that runs without the game ([mod-tests.md](../docs/mod-tests.md)).

## Names in your editor

`vinco-api.lua` is no mod and does not go into one. It tells a code editor all functions of `vh`, with their arguments and answers, and the 2,275 natives that have a name and may be called, so that the editor completes them
and marks mistakes. With [Visual Studio Code](https://code.visualstudio.com) and the extension *Lua* by sumneko (LuaLS): put a file `.luarc.json` into the folder of your mod, with your own path in it:

```json
{"runtime.version": "Lua 5.4", "workspace.library": ["C:/VINCO/examples/vinco-api.lua"]}
```

Then `vh.native("ENTITY::` offers the natives of that group, each with the kinds of its arguments. `python -I tools/natives.py find <words>` also shows where our own mods call one.

## Licence

The examples are part of VINCØ under the [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0). A mod you make out of one has the same licence: [LICENSE-EXPLAINED.md](../LICENSE-EXPLAINED.md#permissions-beyond-the-licence), permission 3.
`vinco-api.lua` holds the names of the GTA VI NativeDB and is under CC BY 4.0: [NOTICE.md](../NOTICE.md#gta-vi-nativedb).
