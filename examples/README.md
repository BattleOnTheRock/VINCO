# Examples for Lua mods

[← VINCØ](../README.md) · [How to write a mod, and every function](../docs/lua-api.md)

| Example | What it shows |
|---|---|
| [hello](hello/README.md) | the smallest mod that does something you can see. Copy it as a start for your own |
| [settings](settings/README.md) | every kind of setting with `vh.settings`, and what a profile keeps |
| [conversation](conversation/README.md) | a conversation in panels, with money and with a permission the player refused |
| [street-prompt](street-prompt/README.md) | one key beside a person in the world |
| [phone-app](phone-app/README.md) | an app on the phone with two pages |
| [map-markers](map-markers/README.md) | places with a name on the map |
| [board-job](board-job/README.md) | a job that stands on the job board of Better Life, with pay and stars |
| [events](events/README.md) | mods that talk to each other, and what to do when nobody answers |
| [bundle](bundle/README.md) | one mod in two parts, each with its own switch and test |
| [parking](parking/README.md) | keeps up to five cars by name and brings them back: natives, spawning, a marker, waiting |
| [small-mission](small-mission/README.md) | somebody asks you for an errand: a conversation, a job against the clock, pay |
| [shop-screen](shop-screen/README.md) | a shop with a screen of its own: goods, a basket, paying, a receipt |

Those from *settings* to *bundle* need the [interface 1.1](../docs/lua-changes.md). **None of them has been tried in the game yet**; each has a test that runs without it.

Each has a folder `mod`, which is what goes to `mods\scripts`, and in it a `test.lua` that runs without the game ([mod-tests.md](../docs/mod-tests.md)).

Templates without a story of their own: [sdk/lua](../sdk/lua/README.md). Step by step: [Write your first role play mod](../docs/first-mod.md).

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
