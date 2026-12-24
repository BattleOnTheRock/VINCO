# Lua mods

VINCØ loads Lua mods from `mods\scripts` (one folder each, `main.lua` + `manifest.ini`). The release brings these built-in mods, all **off** until you switch them on in *MODS › Library*; all are in testing.

| Mod | Folder | What it does | Spec |
|---|---|---|---|
| Air service | `air-service` | Orders for a helicopter or a plane that *you* fly. Everything is on the mod's panel: *MODS > Library > Air service > OPEN*. | – |
| Arena | `arena` | Waves of opponents, *where you want them*: go to a quiet place and press *Start here* on the mod's panel. | – |
| Better Life | `better-life` | Several small mods in one, for a more real and more comfortable game. Each part has its *own switch* on the mod's panel. | [`mods.route-arrows`](Feature-specifications#modsroute-arrows) |
| Big jobs | `big-jobs` | Three targets of our own for you and your crew: crates, a courier truck, a safe. $8,000 to $30,000, less while Economy balances the money. Once in three game days, with two hours of play in between. | – |
| Bounty | `bounty` | The police set a price on your head, and *you* get it if you escape. | – |
| Cases | `cases` | Small crime stories to solve. *Every two game days* somebody gets in touch: say yes, or not now. Or start one on the mod's panel. | – |
| Chaos | `chaos` | Disasters for sandbox fun: *tornado, black hole, meteor shower* and *earthquake*. | – |
| City jobs | `city-jobs` | Work for the city as *firefighter, paramedic, bus driver* or in the *breakdown service*. Choose the job on the mod's panel and press *Start work*. A shift is four hours of the game and ends with a sheet. | – |
| Collector | `collector` | Shows how many cards, treasures, books, magazines, notes and valuables are *in your bag*. What you *once had* stays ticked, sold or not. | – |
| Come back here | `come-back` | Continue where you stopped: after a load the mod takes you back to your *last place*. | – |
| Courier jobs | `courier` | Bring parcels to people before the time runs out. Everything is on the mod's panel: *MODS > Library > Courier jobs > OPEN*. | – |
| Crew | `crew` | Your own group of up to *four people* who keep their names, looks, guns and a *trade* each. They work for you. | – |
| Harbour jobs | `harbour` | Work on the water. Everything is on the mod's panel: *MODS > Library > Harbour jobs > OPEN*. | – |
| Partner | `partner` | Somebody to live with: they stay with you, fight for you, drive you, and have a *mood* of their own. | – |
| Pet dog | `pet` | Your own dog: it follows you, rides along, fetches, learns *tricks* and defends you. | – |
| Photo mode | `photo-mode` | Freezes the world and gives you a free camera for a good picture. And it pays: magazines, estate agents and a racing team buy pictures. | – |
| Police duty | `police-duty` | Be the police: the radio sends you after suspects. Switch *On duty* on in the mod's panel, or press *Call me now*. A uniform if you like: *ME > Look > Uniforms*. | – |
| Sandbox guns | `sandbox-guns` | Three toys for your weapon: *ragdoll*, *freeze* and *gravity*. Pick one on the mod's panel. | – |
| Speed records | `speed-records` | Just drive: the mod keeps your best speed, sprint, quarter mile, braking distance and longest jump, for *every model*, *every class* and the fastest *streets*. | – |
| Taxi fares | `taxi` | Drive people around the city and get paid. Everything is on the mod's panel: *MODS > Library > Taxi fares > OPEN*. | – |
| Train driver | `train-driver` | Drive the city's trains yourself. | – |

# Lua API reference


[← VINCØ](https://github.com/BattleOnTheRock/VINCO/blob/main/README.md)

A Lua mod is a folder with a text file. It can put rows into the menu, call the functions of the game, make cars and people, draw on the screen, keep things
over a restart and talk to other mods. No compiler, no restart of the game. This page is for you if you have never written one, and the place to look things up later.

**Contents:** [Your first mod](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#your-first-mod-in-five-minutes) · [The folder](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-folder-of-a-mod) · [Permissions](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#permissions) · [When your code runs](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#when-your-code-runs) ·
[Values](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#values) · [Calling the game](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#calling-the-game) · [All functions](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#all-functions) · [Events](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#events) · [Talking to people](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#talking-to-people-lines-and-answers-of-your-own) ·
[Conversations](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#conversations-for-missions-of-your-own) · [Errors and limits](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#errors-limits-and-giving-back) · [Testing](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#testing-a-mod) · [Licence and credits](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#licence-and-credits)

`vh` is short for *VINCØ Hook*. `vinco` is another name of the same table: `if vinco then` tells you that your mod runs in VINCØ.

## Your first mod in five minutes

1. In the game's folder open `mods\scripts` and make a folder in it, say `my-first-mod`.
2. Put a text file `main.lua` into it:

   ```lua
   local page = vh.page("My first mod")

   page:action("Say hello", function()
     vh.notify("Hello from Lua")
   end)

   page:key("wave", "Key for hello", "F11", function()
     vh.notify("The key works, too")
   end)
   ```

3. In the menu: *MODS › Library*, then *Reload all mods*. The mod stands in the list, with a switch and its page.
4. Change the file, reload again: the new version runs. *Live reload (watch the mod files)* does that by itself each time you save. The switch is on the page *Lua scripts*,
   which the library lists among its tools.
5. Something wrong? A message says so, only this mod is off, and the page *Lua scripts* shows file, line and reason. *Copy its error with the trace* there puts everything on
   the clipboard. The log has it too: `mods\VINCO\logs`, lines with `lua:`.

The same with a manifest, settings, a counter and a test is [examples/hello](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/hello/README.md): copy that folder as a start for your own.
[examples/parking](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/parking/README.md) shows how to work with cars, [examples/small-mission](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/small-mission/README.md) a small job with a conversation.

## The folder of a mod

`mods\scripts\<folder>\` with a `main.lua` in it is a mod. A folder whose name begins with a dot is left out.

| File | |
|---|---|
| `main.lua` | needed. Text in UTF-8, at most 4 MiB |
| `manifest.ini` | who made it and what it may do, see below. May be missing, but should not |
| `store.json` | written by VINCØ: what your mod keeps with `vh.store`. Never put it into a download |
| `guide.txt` | steps that explain the mod inside the game, see [Guides](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#guides) |
| `test.lua` | the test of the mod: [mod-tests.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/mod-tests.md) |
| anything else | yours, read it with `vh.read_file` |

### manifest.ini

```ini
; A line that begins with ; or # is a note, and so is what follows a blank and one of them.
id = my-first-mod            ; the folder a zip of the mod unpacks to (tools/pack-mod.ps1)
name = My first mod
version = 1.0.0
author = Your name
min_vinco = 1.0.0            ; with an older VINCØ the mod stays off and says why
default = off                ; off until the player switches it on. Without this line it is on
permissions = natives, spawn
summary = What it does, in one sentence
```

The library also reads `category` (Life, Driving, Jobs, World, Displays, Tools or More), `status` (`confirmed`, `testing` or `experimental`) and `needs` (what else has to be
there, in your words, with commas between them). Versions are three numbers with dots, each 0 to 255. Keys nobody knows are skipped.

`min_vicehook` is the line of mods that were made for ViceHook, which had this Lua interface first. VINCØ offers the functions ViceHook had up to 0.12.0. When a manifest has both lines, `min_vinco` counts.

### Permissions

`permissions` names the groups of functions your mod uses. The player sees them in the library. `permissions = none` is right for a mod that needs none of them.
**Without the line the mod may do everything**, and the log says so. A function of a group you did not name raises an error that tells you what to add.

| Group | What it allows | Functions |
|---|---|---|
| `natives` | calls functions of the game | `vh.native`, `vh.throw`, `vh.weapon`, `vh.wears`, `vh.outfit`, `vh.road_near`, `vh.hands_up`, `vh.say`, `vh.speaking`, `vh.last_line`, `vh.hush`, `vh.door_lock` |
| `spawn` | makes and deletes vehicles, people and things, gives weapons, changes vehicle parts | `vh.spawn_vehicle`, `vh.spawn_ped`, `vh.spawn_object`, `vh.give_weapon`, `vh.add_part`, `vh.remove_part`, `vh.delete`, `vh.release` |
| `cash` | moves money and things in the player's bag | `vh.cash_add`, `vh.cash_take`, `vh.bank_add`, `vh.bank_take`, `vh.give_item`, `vh.take_item` |
| `files` | reads and writes files in the mod's own folder | `vh.read_file`, `vh.write_file` |
| `menu` | uses rows of the menu, never risky ones or those with a question | `vh.row`, `vh.widget_look` |

Everything else needs no permission, `vh.store` neither.

### What a mod cannot do

There is no `io`, no `require`, no `debug`, no network and no way to start programs. A mod reads and writes files in its own folder only. From Lua 5.4 you have: `assert`, `collectgarbage`,
`error`, `getmetatable`, `ipairs`, `load` (source text only), `next`, `pairs`, `pcall`, `print` (goes into the log), `rawequal`, `rawget`, `rawlen`, `rawset`, `select`, `setmetatable`,
`tonumber`, `tostring`, `type`, `warn`, `xpcall`, the tables `coroutine`, `math`, `string`, `table`, `utf8`, and of `os` only `clock`, `date`, `difftime`, `time`.

To split a mod into several files, name `files` in the permissions and write `local tool = load(vh.read_file("tool.lua"), "=tool.lua")()`.

## When your code runs

`main.lua` runs **once**, when the mod is loaded. It makes the pages and says what is to be called later. After that your code only runs when something happens. One tick, that is
one picture of the game, goes like this:

```
events of the last tick ........ vh.on              all mods in the order of their folders
answers of questions ........... on_answer, on_use
for each mod: what is due ...... vh.after, vh.every, and what waits in vh.wait
for each mod: every tick ....... vh.on_frame        what is drawn here stands for this one picture
```

Rows and keys call your functions at the moment they are used. Everything runs one after the other, never two things at once, so **the game waits for your code**. Keep what runs every tick
short, and use `vh.every(500, ...)` where twice a second is enough.

**Waiting.** `vh.wait(ms)` lets the game go on and comes back later. It works in functions of `vh.after` and `vh.every` only, so start a longer story like this:

```lua
page:action("Three, two, one", function()
  vh.after(0, function()
    for i = 3, 1, -1 do vh.notify(tostring(i)) vh.wait(1000) end
    vh.notify("Go!")
  end)
end)
```

After a wait the world may be another one: the car is gone, the player is dead. Look again before you go on.

**Pause.** While the game stands (pause screen, or the menu when it pauses the game) the clock of the mods stands, too: `vh.ticks()` does not grow, and no timer comes due. Pages still work and events still come. On the pause screen that is all. While our menu is open over the standing world, `vh.on_frame` runs on every frame all the same, and so does `vh.after(0, ...)`: ask `vh.paused()` first and leave the world alone when it says true.

## Values

**Entities** are persons, vehicles and things. You get them from functions, and `nil` stands for nobody, so check it: the player's car is `nil` on foot. Compare them with `==`. For the key of a table
use `tostring(entity)`, because two answers for the same person are equal but not the same value. The text begins with `entity ` and stays the same for as long as they exist; events name people by it.
An entity you keep can be gone later: ask `ENTITY::DOES_ENTITY_EXIST`.

**Vectors** are tables with `x`, `y` and `z`, in metres. x grows to the east, y to the north, z upwards. Each answer is a new table that you may change.

**Hashes** are numbers the game uses in place of names. `vh.joaat("weapon_pistol")` makes one out of a text. **Model keys** (`vh.model_key`) are longer, 64 bits, and may look negative; that is all right, and the store keeps them whole.

**Angles are radians** wherever the game gives or takes them, `vh.spawn_vehicle` and the like included: 0 looks north, and they grow to the left, so west is about 1.57. `math.deg` and `math.rad` turn one into the other.
Five functions of VINCØ use **degrees** instead: `vh.road_near`, `vh.gps_route`, `vh.draw_arrow`, `vh.draw_mark` and `vh.draw_arrow3d`.

**Times** are milliseconds, seconds only where it says so. **Colours** are 0xRRGGBBAA, the last two digits for how solid it is (`0xFFFFFFFF` is plain white).

## Calling the game

The game's own functions are called *natives*. There are 6,829 of them, 2,277 with a name:

```lua
local me = vh.native("PLAYER::PLAYER_PED_ID")
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
vh.log(at.x, at.y, at.z)
```

Give exactly as many arguments as the native has, each of its kind: an entity (or `nil`), a vector, a number, a whole number, true or false. A mistake is an error that says which argument was wrong; a name that
does not exist is one that proposes similar names.

**Finding the right one.** `python -I tools/natives.py find vehicle speed` in the source of VINCØ lists the natives with all these words in their names, each as you write it in Lua, with its answer and up to three places in our own
mods that use it. A call that works is the best description there is. `find --id 0x...` looks one up by its number.
[examples/vinco-api.lua](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/vinco-api.lua) brings all names and all functions of this page into your editor: [how](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/README.md#names-in-your-editor).

**How sure is a name?** Nobody outside knows the real names of all natives. The tool says it for each: *tried in the game*, *follows from the game's code*, *named by somebody else, not checked*. **guide-order-conflict** means that the
place of the native in the game speaks against its name: do not rely on it. **unnamed** ones are called `_0x...`: they can be called, but nobody knows what they do. Names of arguments are not known at all, only their kinds.

**When the game stumbles.** Some natives crash when they get something they do not expect. VINCØ catches that: your call then answers 0, false or `nil`, and the log says which native it was and where you called it. A native that crashes
three times in a row is not called any more until the game starts anew. So an odd 0 is a reason to look into the log. Not everything can be caught; save before you try unknown natives.

**Natives that want an address** (a place where the game reads or writes something) cannot be called from Lua. For the useful ones there are functions of `vh`, such as `vh.delete`, `vh.release`, `vh.weapon`, `vh.hit_bone`, `vh.road_near`,
`vh.street`, `vh.say` and `vh.world_to_screen`; the tool names the function instead of the call. Where it shows **any** as the kind of an argument, nobody has written down what belongs there. Often it is an address, so expect that such a native does not work from Lua.

## All functions

Square brackets: may be left out. *Permission*: what your manifest has to name. There are two kinds of failure: what **you** did wrong (a text where a number belongs, a value outside its limits) is an error with file and line; what just
does not work **now** answers `nil` or `false`, mostly with the reason behind it. `vh.has("name")` tells whether this version has a function.

### The mod, time and events

**The mod itself**

| Function | |
|---|---|
| `vh.mod` | a table, no function: `folder`, `name`, `version` and `author` of this mod |
| `vh.has(path)` -> bool | is there such a function? `vh.has("draw_icon")`, `vh.has("store.keys")`. True also when your manifest does not name its permission |
| `vh.log(...)` | one line in the log, any values. The last 20 stand beside the mod on the page *Lua scripts* |
| `vh.notify(text)` | a short message on the screen |
| `vh.translate(text) -> string` | the text in the language of the menu when it knows it, else the same text |
| `vh.version()` -> text | the level of the Lua interface, always `"0.12.0"`. It is **not** the version of VINCØ and does not grow: use `vh.has` to ask for a function and `min_vinco` for a version |

**When your mod is called**

| Function | |
|---|---|
| `vh.on_frame(fn)` | every tick, for as long as the mod runs |
| `vh.on_stop(fn)` | runs when the mod ends: switched off, loaded again, or stopped by an error. See [Giving back](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#giving-back) |
| `vh.on_talk(fn)` | `fn(ped)` when the player wants to talk to somebody (the short right click). Answer `true` and this person is yours; else the next mod is asked, then the menu. One for each mod, `nil` takes it back |

**Messages between mods**

| Function | |
|---|---|
| `vh.emit(event, [value])` | tells an event to all mods, yours too, in the next tick. The value: anything JSON can hold, at most 32 KiB |
| `vh.off(id)` -> bool | stops listening |
| `vh.on(event, fn)` -> id | calls `fn(event, value)` when this [event](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#events) is told. `"*"` in place of its name hears all of them |

**Time: clocks, waiting, timers**

| Function | |
|---|---|
| `vh.after(ms, fn)` -> id | once, after that time. 0: the next tick |
| `vh.cancel(id)` -> bool | ends a timer of `vh.after` or `vh.every`; false when it is over already |
| `vh.cancel_all()` -> count | ends all timers of the mod |
| `vh.clock()` -> ms, count | a fine clock for measuring, and how many natives this mod has called so far |
| `vh.every(ms, fn)` -> id | again and again. What was missed is not made up for |
| `vh.game_time()` -> ms | the game's own timer |
| `vh.paused()` -> bool | does the world stand still? |
| `vh.ticks()` -> ms | the clock of the mods. It stands in a pause |
| `vh.wait([ms])` | waits without holding the game, in functions of `vh.after` and `vh.every` only |

### Natives, models, spawning

**The game's functions and names**

| Function | Permission | |
|---|---|---|
| `vh.joaat(text)` -> number | | the hash the game makes of a name, whatever the capitals |
| `vh.native(name, ...)` | natives | calls a function of the game, see [above](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#calling-the-game) |

**Looking up models**

| Function | Permission | |
|---|---|---|
| `vh.find_model(name)` -> key, kind; or nil | | the key of the model with this name, which has to be exactly as the library shows it; kind is `vehicle`, `ped` or `object` |
| `vh.model_key(entity)` -> number or nil | | the key of the model of somebody or something |
| `vh.model_name(key)` -> name, kind; or nil | | the name that belongs to such a key, in the lists of the menu |

**Making something, and giving it back**

| Function | Permission | |
|---|---|---|
| `vh.delete(entity)` -> bool | spawn | deletes something **this mod** made, at once |
| `vh.release(entity)` -> bool | spawn | you are done with something you made: the menu deletes it when nobody looks. Better than `vh.delete` for everything the player sees |
| `vh.spawn_object(model, vector, [heading])` -> entity or nil | spawn | makes a thing; its heading is not used |
| `vh.spawn_ped(model, vector, [heading])` -> entity or nil | spawn | makes a person or an animal |
| `vh.spawn_vehicle(model, vector, [heading])` -> entity or nil | spawn | makes a vehicle. `model` is the key from `vh.find_model` or `vh.model_key`, the heading in radians. `nil` when *SETTINGS › Labs › experimental spawning* is off or the game made none. The game may stand for a moment until the model is there |

**Parts and weapons**

| Function | Permission | |
|---|---|---|
| `vh.add_part(entity, part)` -> bool | spawn | puts a part on |
| `vh.give_weapon(ped, weapon)` -> bool | spawn | the hash or the name of a weapon |
| `vh.remove_part(entity, part)` -> bool | spawn | takes one off |

**Asking and ordering**

| Function | Permission | |
|---|---|---|
| `vh.hands_up(ped, [ms], [towards])` -> bool | natives | somebody raises the hands: 1 to 20,000 ms, 10,000 when left out, -1 for good |
| `vh.session()` -> number | | the same number as long as the game runs, another one after its next start |
| `vh.vehicle_parts(entity)` -> list, bool | | the numbers of the parts on a vehicle. The second value says whether the list is complete |

A mod is stopped, never the things it made: cars and people stay until you delete or release them. VINCØ remembers the last 256 things a mod made.

### Pages and rows

`local page = vh.page("Title")` makes a page. The first one is what *OPEN* in the library shows. Make a page once and fill it again with `page:clear()`: a mod has at most 100.

| Function | |
|---|---|
| `vh.page(title)` -> page | a new page |
| `page:action(label, fn)` -> row | a button |
| `page:toggle(label, on, [fn])` -> row | a switch; `fn(on)` after each change |
| `page:choice(label, options, [at], [fn])` -> row | one of a list of texts; `at` and `fn(number)` count from 1 |
| `page:slider(label, low, high, step, [value], [fn], [unit])` -> row | a number, at most 201 steps; `fn(value)` after each change. The unit stands behind the number, `"$"` in front |
| `page:key(id, label, key, fn)` -> row | a key the player can change here. `key` is the [name](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#keys-and-the-menus-own-rows) of the first one, a text, or `nil` for none. `fn()` when it is pressed while the menu is closed. The choice is kept in the store as `key.<id>` |
| `page:status(label, fn)` -> row | shows what `fn()` answers, asked twice a second while the page is on the screen |
| `page:section(title)` | a heading |
| `page:info(text)` | a note over the whole width |
| `page:help(text)` | the text beside the row you added last |
| `page:link(label, page)` | goes to another page of the mod |
| `page:settings(list, [changed])` -> table | a whole block of settings, see below |
| `page:set(row, value)` | what a switch, a choice or a slider shows; its function is not called |
| `page:title(text)` | another title |
| `page:clear()` | takes all rows away, also from inside the function of one of them |
| `page:open()` | shows this page |
| `vh.open_page([title])` -> bool | opens the menu on the page of **your mod** with this title, without one on the first; false when the menu cannot open now. A title none of your pages has is an error |
| `vh.back()` | one page back |
| `vh.ask_text(title, [start], fn)` | the player types a line; `fn(text)` after Enter. After Esc nothing is called. One question at a time for all mods |

**Settings in one go.** The usual page of settings needs no function for each row. The values are kept in the store as `cfg.<id>`:

```lua
local cfg = page:settings({
  {id = "sound", section = "Settings", label = "Sound", default = true, help = "A tone with each message."},
  {id = "speed", label = "Top speed", min = 20, max = 200, step = 5, default = 80, unit = "km/h"},
  {id = "side", label = "Side", options = {"left", "right"}, default = 2},
}, function(id, value) vh.log(id, value) end)        -- may be left out

if cfg.sound then vh.notify("Up to " .. cfg.speed) end   -- cfg is always up to date
```

`options` makes a choice (its value is a number from 1), `min`, `max` and `step` a slider (it needs a `default`), neither of them a switch. `was` is a value an older version of your mod had stored elsewhere. The last row
puts everything back to the defaults.

### Keys and the menu's own rows

| Function | Permission | |
|---|---|---|
| `vh.hotkey(key, fn)` | | `fn()` when the key with this name is pressed while the menu is closed; `nil` in place of the function takes it off. Better use `page:key`, so that the player can change it |
| `vh.key_down(key)` -> bool | | is it held down right now? The name, or the number `vh.key_code` gave |
| `vh.key_code(key)` -> number or nil | | the Windows number of the key with this name, `nil` when there is none of this name |
| `vh.row(tab, row, [value])` -> true, state; or nil, why | menu | uses a row of the menu by the names on the screen: `vh.row("Wanted", "Never wanted", true)`. Without a value a switch flips, a button runs, a choice moves on. Risky rows and those with a question are refused. A mod you switch on or off this way starts or stops when the call into your mod is over |
| `vh.row_state(tab, row)` -> true, state; or nil, why | | reads such a row |
| `vh.widget_look(name, [look])` -> look or nil | menu | how a widget looks, `"all"` for all of them: `{size = 60 to 160, opacity = 20 to 100, design = 1 to 6}`. What you leave out stays |
| `vh.shown(value, [tell])` -> true, place; false; or nil | | has the menu a display for this value? Then leave yours away, so that nothing stands on the screen twice. `place` is where it stands: `{x, y, w, h}`, so that yours can go beside it. `nil`: a value the menu does not know. See below |

**Values of `vh.shown`**: `speed`, `fuel`, `belt`, `speed_limit`, `money`, `stars`, `ammunition`, `weather`, `time`, `street`, `turn` (the next one of the route), `health`, `stamina`, `values` (the bars of `vh.meter`). It says whether the player has such
a display switched on, also while it rests or all widgets are hidden: whoever hid them does not want yours in their place. Ask anew each time you draw: `if not (vh.has("shown") and vh.shown("turn")) then ... end`.
`tell` says something the menu does not know by itself, and it holds for two seconds: `vh.shown("belt", true)` the belt is not fastened (the light in the speedometer), `vh.shown("money", true)` the wallet and the bank are wanted now,
`vh.shown("values", true)` your mod shows the values of the mods itself, so the menu need not switch its Status widget on for them.

**Names of keys**: `A` to `Z`, `0` to `9`, `F1` to `F24`, `NUMPAD0` to `NUMPAD9`, `ADD`, `SUBTRACT`, `MULTIPLY`, `DIVIDE`, `DECIMAL`, `UP`, `DOWN`, `LEFT`, `RIGHT`, `HOME`, `END`, `PAGEUP`, `PAGEDOWN`, `INSERT`, `DELETE`,
`RETURN`, `SPACE`, `TAB`, `BACK`, `ESCAPE`. Any other key: its Windows number, 1 to 254, as a **text** in quotes: `"0x5B"`.
A name is always a text. `vh.hotkey` and `page:key` stop the mod when you write `0x5B` without the quotes, for Lua makes the number 91 of it, and no key is called "91"; only `vh.key_down` takes a number. The numpad moves in the menu, but it is free while the menu is closed.

**Keys to leave alone:** `F5` to `F10` belong to the game layer (VODKA, Larp), `F4` opens the menu and `INSERT` reloads the plugins. As the first key of a row they would do both things at one press, and the player could not choose them
again: the menu refuses them there. Give `nil` when your mod does not need a key from the start.

### Files, JSON, storage

`vh.store` keeps values for your mod, over a restart, too. It needs no permission and no file work.

| Function | Permission | |
|---|---|---|
| `vh.store.get(key, [default])` -> value | | what is stored, else the default. A table is **the stored one itself**, not a copy: when you change it, call `vh.store.set` to have it written |
| `vh.store.set(key, value)` | | keeps numbers, texts, true and false, and tables of them, at most 2 MiB. `nil` deletes |
| `vh.store.delete(key)` | | takes a key out |
| `vh.store.keys()` -> list | | all keys, sorted |
| `vh.store.clear()` | | empties it |
| `vh.read_file(path)` -> text; or nil, why | files | a file in the mod's folder, also `"data/list.txt"`, up to three folders deep. `nil` when it is not there or larger than 4 MiB; `nil` and the reason when another program holds it: then do not write over it |
| `vh.write_file(name, text)` | files | writes a file directly into the mod's folder, never into a folder in it: whole or not at all, at most 4 MiB. When it cannot be written, that is an error |
| `vh.json.encode(value)` -> text | | a value as JSON |
| `vh.json.decode(text)` -> value; or nil, why | | and back |

**Names of files** and of each folder on the way are up to 64 characters long: English letters, digits, `-` and `_`, with single dots inside. A blank, an umlaut, a `\`, two dots in a row or a dot at either end is an **error**, not a `nil`: `"my list.txt"` and
`"data/größe.txt"` stop the mod. So do names that Windows keeps for itself, such as `con` or `nul`.

The store is a file of its own for each mod and is written about once a second. It is not part of the game's save: loading an older save does not turn it back. JSON holds tables that are either a list or have texts as keys,
not both, and no functions or entities.

### Notes, jobs and questions

These are the panels of VINCØ. The player moves and sizes them, and they stay out of the way in scenes of the game.

| Function | |
|---|---|
| `vh.note(text)`, `vh.note{kind, title, text, amount, seconds}` -> bool | a note in the corner. `kind`: `info`, `alarm`, `error` or `receipt`; `amount` stands on the right (`"$150"`); `seconds` up to 30, 0 or left out: by the length of the text |
| `vh.task_line(id, {left, mid, right, progress, warn})` | a line at the top of the screen for a job that runs. `progress` 0 to 1 draws a bar, `warn` turns the middle amber. **Tell it again at least once a second**, else it goes. `vh.task_line(id)` takes it away |
| `vh.prompt{text, price, at, entity, radius, on_use}` -> id or nil | one key for something in the world: shown while the player is within `radius` metres (2.5) of the place `at` or of the entity. `on_use()` each time; the prompt stays until `vh.note_close` |
| `vh.talk{text, name, side, level, options, ped, seconds, on_answer}` -> id or nil | somebody asks, up to nine answers. The panel stands beside `ped`; `level` 1 to 5 shows how they feel about you |
| `vh.call{text, name, yes, no, ped, seconds, on_answer}` -> id or nil | yes or no while the game goes on. The answers are `"yes"` and `"no"`; without `seconds` it waits for 20 s |
| `vh.decide{title, text, note, options, confirm, cancel, seconds, on_answer}` -> id or nil | choose, then confirm. Up to six options; without any it is a yes or nothing |
| `vh.note_close(id)` | takes a prompt or question of yours away. Its function is not called |
| `vh.note_keys()` -> yes, no, use | the keys the player has for them right now, as texts |

An **option** is a text, or `{id = "pay", text = "Pay the fine", right = "$120", why = "Not enough money", danger = true}`: with `why` it is grey and says so, `danger` makes it red. Without `id` it is its number, as a text.

`on_answer(id, why)` is called exactly once. Without an answer `id` is `nil` and `why` one of `closed`, `timeout`, `gone` (the person left), `scene` (a scene of the game began), `unseen` (it waited behind others and never came up) or `read` (a talk
without options was read). So nothing but the right `id` is a yes. When the function gives `nil` instead of a number, the panel cannot come now and `on_answer` is never called.

```lua
vh.talk{ped = driver, name = "Driver", text = "Where to?", seconds = 20,
  options = {{id = "town", text = "Into town", right = "$20"}, {id = "beach", text = "To the beach", right = "$35"}},
  on_answer = function(id)
    if id then vh.notify("To the " .. id) end
  end}
```

A question waits at most 120 seconds: a larger `seconds` counts as 120, then the answer is `nil, "timeout"`. With 0, or without `seconds`, a talk and a decision wait until the player answers.

**Lengths** in bytes. A longer text is cut, and that is no error (`é` and `ø` are two bytes, a character is never cut in half):

| Texts of | At most |
|---|---|
| note | `title` 60, `text` 300, `amount` 16 |
| line of a job | `left` 90, `mid` 60, `right` 40 |
| prompt | `text` 60, `price` 24 |
| question | `name` 40, `title` 40, `text` 260, `side` 24, `note` 160, `yes` 30, `no` 30, `confirm` 30, `cancel` 30 |
| option | `id` 40, `text` 70, `right` 24, `why` 80 |

### Other things on the screen

| Function | |
|---|---|
| `vh.hud.hint(body, [title], [seconds])` -> id or nil | the game's own hint box. This one and the next two take texts of 1 to 255 bytes and up to 60 s; more is an error |
| `vh.hud.tip(text, [seconds])` -> id or nil | the game's tip |
| `vh.hud.toast(text, [seconds])` -> id or nil | the game's short message |
| `vh.hud.clear(id)` | takes a hint down early |
| `vh.meter(id, label, value, [icon])` -> bool | a bar in the widget *Mod meters*. `id` and `label` have 1 to 23 bytes, `value` is 0 to 1; anything else **is an error, it is not cut**. The icon: `none`, `food`, `drink` or `sleep`. Six bars for all mods together; false when there is no room. `vh.meter(id)` takes it away |
| `vh.dim(alpha, [ms], [caption])` | darkens the game, 0 to 1, within `ms`, with a caption of up to 120 bytes. It lifts by itself 30 s after the last call and when the mod ends |
| `vh.guide([steps], [title])` -> bool | plays texts one after the other on a card; without steps those of `guide.txt` |

### Guides

`guide.txt` explains your mod inside the game. One step a line, at most 40; `title: ...` gives the title, lines with `#` are notes. The player goes on with NUM . and can play it again from the library.

```
title: Parking
Keeps up to *five cars* and brings them back.
do car: Sit in a car you like.
do menu: Open the menu and choose *Keep this car*.
do key bring: Now press {bring}.
```

`*words*` stand out, `{bring}` shows the key the player has on the row `page:key("bring", ...)`, and `numpad 5` becomes a key by itself. A step can wait for the player: `do key ID:` until that key is pressed, `do car:` and `do foot:` until they sit in a vehicle or
left it, `do menu:` until the menu was opened, `do event NAME:` until a mod sends this event.

### Apps on the phone

| Function | |
|---|---|
| `vh.phone_app{id, name, icon, colour, view}` -> bool | an app on the player's phone, beside the game's. `id` up to 40 bytes, `name` up to 24, both are cut. False when the phone has no room left. The same `id` again takes the place of the old one |
| `vh.phone_remove(id)` | takes it away |
| `vh.phone_badge(id, n)` | the number on its tile, 0 to 99 |
| `vh.phone_open(id, [path])` -> bool | goes to a page of your app, only while the apps are open |

`view(path)` answers with the page to show. It is asked when the page opens and once a second while it is on the screen; `""` is the first page, all other paths are words of your own:

```lua
vh.phone_app{id = "garden", name = "Garden", icon = "home", colour = 0x4CAF50, view = function(path)
  if path == "beds" then return {title = "Beds", "Tomatoes", "Peppers"} end
  return {title = "Garden",
    {text = "Beds", sub = "What grows where", open = "beds"},
    {kind = "bar", text = "Water", value = 0.4, tone = "warn"},
    {kind = "button", text = "Water everything", confirm = "Use 20 l?", on = function() vh.notify("Done") end}}
end}
```

An item is a text or a table. `kind`: `row` (when left out), `head`, `section`, `text`, `button`, `step`, `bar`, `chart`, `card`.

| Field | |
|---|---|
| `text`, `sub`, `right` | the words, 70, 90 and 40 bytes, 600 for the kind `text` |
| `tone` | `good`, `warn`, `bad` or `quiet` |
| `open` | choosing it goes to this path |
| `on` | a function, called with 0, or with -1 and 1 for a `step` |
| `confirm`, `danger`, `why` | a question first; red; grey with this reason |
| `value` | 0 to 1 for a `bar` |
| `points` | up to 60 numbers for a `chart` |
| `fields` | up to eight pairs for a `card`: `{{"Number", "L3F2"}, {"Valid", "yes"}}` |

Icons: `dot`, `bank`, `chart`, `mail`, `card`, `call`, `globe`, `tax`, `car`, `heart`, `bag`, `home`, `shield`, `note`, `gear`. At most 24 apps for a mod, 48 for all, 80 items on a page.

### The world

| Function | Permission | |
|---|---|---|
| `vh.nearby_people([radius], [max])` -> list | | living people around the player, the nearest first: 60 m and 24 when left out, at most 120 m and 48. Never the player or the other main character |
| `vh.nearby_vehicles([radius], [max])` -> list | | the same for vehicles, 60 m and 16 when left out, at most 120 m and 32. In dense traffic it is not complete: the game names only the cars nearest to you, and a few further ones come from the people around. So cars can be missing in the middle of a long list, and a place without one in it need not be free: `examples/parking` trusts the first 16 |
| `vh.aimed_entity([within])` -> entity or nil | | what the player aims at, or did within that many ms |
| `vh.throw(entity, vx, vy, vz)` -> bool | natives | pushes it with this speed in m/s, at most 80. Never the player, their car or people in vehicles |
| `vh.road_near(vector)` -> vector, heading; or nil | natives | the nearest point of a road and its direction, **in degrees** |
| `vh.street(vector)` -> road, crossing, area, region | | names, `nil` for each one there is none of |
| `vh.gps_route([ahead], [step])` -> list or nil | | points of the route to the player's waypoint, every `step` metres (8) up to `ahead` (120, at most 500): `{x, y, z, h, d, turn}`; `h` in degrees, `d` metres along the way, `turn` the number of the turn symbol |
| `vh.doors_near(x, y, z, [radius])` -> list or nil | | real doors, the nearest first: `{id, x, y, z, far, open, locked, lockable}`; 45 m when left out, at most 100 |
| `vh.door_lock(id, locked)` -> ok, message | natives | locks or opens a door you know from `vh.doors_near`. The answer says that the order was given |
| `vh.mission()` -> bool or nil | | does a mission or an activity run? Leave the player alone then |
| `vh.units()` -> text | | `"imperial"` or `"metric"`, as the menu shows them |
| `vh.scene()` -> text, text; or nil | | the situation in one word, and how the player moves (see the event `scene`) |
| `vh.speedometer_cruise()` -> bool | | is the speedometer's own cruise control on? |

### People

| Function | Permission | |
|---|---|---|
| `vh.weapon(ped)` -> hash or nil | natives | the weapon in the hand |
| `vh.hit_bone(ped)` -> hash or nil | | where somebody was hit last: the hash of the bone's name |
| `vh.wears(ped)` -> list or nil | natives | the pieces of clothing |
| `vh.outfit(ped)` -> table or nil | natives | what they add up to: `pieces`, `known`, `warm` (0 to about 1), `jacket`, `mask`, `uniform` (`police`, `tactical`, `military`, `fire`, `ranger`, `guard` or missing) |
| `vh.story_person(ped)` -> bool | | somebody of the story, a mission or an event: leave them alone |
| `vh.say(ped, line, [take])` -> bool, why | natives | a line of the game's own voice. `line`: a short name from `vh.lines`, a name of the game's, or its number. True means that the game took it; a voice that does not have the line stays silent |
| `vh.speaking(ped)` -> bool, number, name | natives | does somebody speak now, and which line |
| `vh.last_line(ped)` -> number, name; or nil | natives | what they said last |
| `vh.hush(ped)` -> bool | natives | ends such a line, never one of the story |
| `vh.lines()` -> list | | all short names: `{say, name, number, heard}`; `heard`: somebody has heard it in this game |

### Money and things

All of it goes through the same checked bookings as the menu's own money rows. Each answers `ok, message`.

| Function | Permission | |
|---|---|---|
| `vh.cash()` -> dollars or nil | | the wallet |
| `vh.bank()` -> dollars or nil | | the account |
| `vh.cash_add(amount)`, `vh.cash_take(amount)` | cash | 1 to 5,000 in, 1 to 20,000 out |
| `vh.bank_add(amount)`, `vh.bank_take(amount)` | cash | 1 to 2,000,000, booked a moment later |
| `vh.give_item(hash, [count])`, `vh.take_item(hash, [count])` | cash | 1 to 10 things into the bag or out of it |

```lua
local paid, why = vh.cash_take(50)
if not paid then return vh.notify("Not paid: " .. why) end
```

### Goods and weather

| Function | |
|---|---|
| `vh.goods(group)` -> list; or nil, why | the game's own goods of one group: `{hash, name, kind}`. `name` is in the language of the game; `kind` is the heading a card, a film or an animal stands under, often empty |
| `vh.weather_name(hash)` -> text or nil | our English words for a kind of weather, `"Scattered clouds"`; `vh.translate` turns them into the player's language |

Groups: `food`, `health`, `tools`, `cards`, `finds`, `passes`, `reading`, `films`, `valuables`, `story`, `carry`, `hunting`, `loot`, `vouchers`, `other`. Any other word is an error.

The menu reads the list out of the running game, so it takes a while after the start: until then the answer is `nil, "reading"`. After a change of the game's language it is the same for some seconds, until the new names are together: keep the list you have. The event `goods_changed` tells that there is a list, or a better one. Keep `hash`, never the name: names change with the language.

```lua
local function look()
  local cards, why = vh.goods("cards")
  if cards then vh.log(#cards .. " cards") elseif why ~= "reading" then vh.log("no list: " .. why) end
end
look()
vh.on("goods_changed", look)
```

### Markers on the map

**Putting one on the map and taking it away**

| Function | |
|---|---|
| `vh.marker_add(vector, [style])` -> id or nil | styles: `waypoint` (when left out), `friendly`, `objective`, `safehouse`, or the hash of one |
| `vh.marker_add_for(entity, [style])` -> id or nil | follows somebody or something, and stays where it was when they are gone |
| `vh.marker_remove(id)` -> bool | |

**Changing one of yours**

| Function | |
|---|---|
| `vh.marker_colour(id, colour)` -> bool | `red`, `green`, `light_blue`, `yellow`, `gold`, `orange`, `purple`, `pink`, `white`, `grey`, or the hash of a blip modifier; `nil` for the colour of the style. `false`: the colour is not on the marker |
| `vh.marker_move(id, vector)` -> bool | puts it elsewhere; it follows nobody any more |
| `vh.marker_name(id, name)` -> bool | its name: a key of the game's own text table, or the hash of one. Free text is not possible |
| `vh.marker_scale(id, size)` -> bool | above 0, at most 10 |
| `vh.marker_sprite(id, icon)` -> bool | its symbol, by the game's name, for example `"BLIP_EMOJI_FIRE"`, or the hash of one |

Only markers of your own mod can be changed. They go when the mod ends.

### Drawing

Everything drawn stands for one picture, so call these in `vh.on_frame`. Places are 0 to 1 from the top left corner, sizes are parts of the screen's height.

| Function | |
|---|---|
| `vh.world_to_screen(x, y, z)` -> sx, sy; or nil | where a place of the world is on the screen; `nil` behind you |
| `vh.draw_as(kind)` | what this mod draws from here until the picture is done: `"display"`, `"marker"`, `"guide"`, `"threat"`, `"effect"` or `"warning"` |
| `vh.draw_rect(x, y, w, h, rgba)` | a box, from its top left corner |
| `vh.draw_text(text, x, y, size, rgba, [align])` | `align` 0 left, 1 middle, 2 right; 120 bytes |
| `vh.draw_icon(name, x, y, size, rgba, [plate])` -> bool | a symbol around this point, on a round plate if you give its colour; false for a name there is none of |
| `vh.draw_mark(x, y, size, angle, rgba)` | a slim dart, turned clockwise from straight up, in degrees |
| `vh.draw_arrow(x, y, size, angle, [opacity])` | the arrow of the navigation, the same way |
| `vh.draw_arrow3d(x, y, z, heading, [options])` | a solid arrow lying in the world, `heading` in degrees. Options: `size`, `opacity`, `height`, `pitch` (degrees), `lead` (0 to 2 frames), `color` (`mint`, `blue`, `amber`, `pink`, `white`), `style` (`"chevron"` or `"arrow"`), `turn`, `hover`, `light`. At most 40 a frame |

**What is shown when** (*ME › View*, in testing): the player chooses how much stands on the screen in a fight, at the wheel or in a talk, and what you draw follows by itself: it is shown, faint or away. Do nothing for it. What it counts as goes by the drawing: 3D and flat arrows are a guide, symbols a marker, darts a threat, a box over the whole screen an effect, everything else a display. If that is wrong, call `vh.draw_as` first. A `"warning"` is always there, so keep it for what the player must not miss.

Symbols: `pin`, `cross`, `pill`, `shield`, `flame`, `bars`, `scales`, `anchor`, `hall`, `book`, `bank`, `card`, `coins`, `pump`, `bolt`, `wrench`, `garage`, `drop`, `car`, `key`, `parking`, `gun`, `target`, `shirt`, `bag`, `screen`, `gem`, `scissors`,
`needle`, `dumbbell`, `fork`, `glass`, `cup`, `note`, `ticket`, `trophy`, `star`, `church`, `bed`, `gear`, `bus`, `train`, `plane`, `helicopter`, `boat`, `signpost`, `mask`, `home`, `flag`.

## Events

Mods talk to each other with events, and the menu tells some of its own. Name an event as you like, with up to 128 characters: letters without accents, digits, and the signs `_`, `:`, `.` and `-`. A blank or anything else is an error. Everybody hears every event, so check what you get: `if type(v) ~= "table" then return end`.

| Event of the menu | When | Value |
|---|---|---|
| `player_spawned` | after a load, a death or a change of the character | `{}` |
| `player_died` | | `{}` |
| `entered_vehicle`, `left_vehicle` | the player sits in a vehicle, or no longer | `{}` |
| `wanted_changed` | | `{level, was}` |
| `goods_changed` | `vh.goods` has a list now, one with more names, or one in another language | `{}` |
| `menu_opened`, `menu_closed` | | `{}` |
| `scene` | the situation has changed | `{now, was, way}` |
| `mod_loaded` | a mod was started | `{mod}`, its folder |
| `interface` | the setup chose a set of displays: which of those that mods draw are to be on | `{arrows, markers, threats, bars, gamehud}`: true or false. One that is missing stays as it is: a choice of the player's own only switches on |
| `talked` | the player said something to somebody | `{what, mood, first, who}`, `who` is `tostring(ped)` |

`now` and `was` of `scene` are what `vh.scene()` answers, the strongest first: `loading`, `film` (a scene), `pause`, `shop`, `studio`, `menu`, `photo` (free camera or clean mode), `dead`, `arrested`, `dark` (a mod's black screen), `talk` (a panel of ours asks), `fight`, `wanted`, `call`, `phone`, `conversation` (the game's own), `prison`, `mission`, `armed`, `idle`, `calm`. While all is calm and the player does not walk, the word is how they move. `way` always is that: `on_foot`, `driving`, `passenger`, `flying`, `boat`, `swimming`. A situation lasts a few seconds longer than what caused it, so your mod need not wait by itself.

Only changes are told. When your mod starts, look for yourself how things are.

**Parts of Better Life that answer you.** They only hear you while they are switched on. These are the ones most mods need, [the whole table](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#events-between-the-mods) follows below:

| You send | What happens |
|---|---|
| `guide_to` `{name, x, y, z, from, kind}` | *Map markers* leads the player there; `guide_off` `{from}` ends it. `from` is the name of your mod |
| `places` `{from, list = {{name, x, y, z}, ...}}` | *Map markers* offers these places in its list, up to 24 |
| `place_find` `{["for"], kinds, from, to, most, words}` | *Map markers* looks for real places between `from` and `to` metres away and answers with `place_found` `{["for"], list = {{name, kind, what, x, y, ground, open}, ...}}`, the nearest 12, or `most` of them, up to 40. `words`: only places with one of these words in the name. `open`: whether such a place is usually open now, missing when it always is. Kinds: `food`, `shop`, `fun`, `sight`, `hotel`, `service`, `transport`, `help`, `gas`, or a single one like `hospital` |
| `friend_add` `{name, model, who}` | *Friends* gets to know somebody and answers `friend_added` `{who, ok}` |
| `day_line` `{from, text}` | a line for the news of the day |
| `suspect_ready` `{who, from, mine, loose}` | a patrol car of *City services* fetches somebody who was arrested. `mine`: your mod made this person; `loose`: nobody holds them yet. It answers with `suspect_state` `{who, state, text}`: `waiting` or `coming`, `near`, `here` (from now on give them no more tasks), at the end `taken` or `refused`. `suspect_drop` `{who}`: you give up |
| `own_arrest` `{from, level, fine, ride, talk, officer}` | the player gave up and *City services* takes them to the station: `ride` is `"whole"`, `"part"` or `"skip"`, `officer` the one who saw it. It answers with `own_arrest_state` `{state, ...}` again and again; at the station say what came of it with `own_arrest_end` `{how = "fine"}` or `{how = "prison"}`, or call it off with `own_arrest_stop` |

*People answer* tells `person_said` `{what, voice, mood, who}` when somebody on the street answered the player.

### Events between the mods

What the built-in mods and the parts of *Better Life* tell each other. Your mod may send and hear all of it: a job of yours stands on the job board, a paper of yours in Documents, a deed of yours in the paper. Nobody has to be there.
When the mod you ask is switched off, no answer comes, so always have a way without it.

- **Lists are asked for.** Whoever hears `contacts_ask`, `docs_ask`, `web_ask`, `places_ask`, `job_ask`, `date_ask` or `with_ask` sends its list again. The phone forgets a list after 30 seconds without news of it.
- **`from` is your mod**: always the same short name. An answer such as `job_take`, `doc_do`, `web_do` or `contact_call` goes to everybody, so look whether `from` is yours.
- **`who` and `ped` are a text**, `tostring(ped)`, for a person can't be sent. A place is `{x, y, z}`.
- **Pages for the phone** (`items` of `docs` and `web_site`) are made of the items of [Apps on the phone](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#apps-on-the-phone), but in place of the function `on` stands `act`, a word that comes back in `doc_do` or `web_do`. In `web_site` a row with `open = "cars"` leads to `pages.cars`. The kind `chart` is not taken over.
- What comes from others can be wrong or missing. Check every field you use.

*Sent by* and *Heard by* name the folders of the mods; where a mod sends or hears nothing here, the event is there **for your own mods**. `python -I tests/events_doc_test.py --list` names all of them.

<!-- events:start -->
| Event | Fields and what they say | Sent by | Heard by |
|---|---|---|---|
| `address` | `{from, name, area}` the home the player lives in | home | for your own mods |
| `aid` | `{from, who}` first aid for the person `who` begins | injuries | hospital |
| `aid_taken` | `{who, from}` somebody else looks after this person now | firefights, hospital | injuries |
| `air_done` | `{kind, stars}` an order in the air is finished | air-service | for your own mods |
| `ambulance` | `{}` medics treated the player: *Injuries* dresses the wounds | bleeding-out, city-services, crew, hospital | bleeding-out, injuries |
| `ambulance_done` | `{wounds, needs}` the answer: how many wounds were dressed, `needs` a clinic all the same | injuries | city-services |
| `area_name` | `{area, value, known}` every five seconds: the area of the player and their name there, 0 to 100; `known` when anybody knows them there | street-life | backroom, business, home, map-markers, people-talk, planner |
| `at_home` | `{from, id, name, kitchen, desk, gym, dog, workshop, x, y, z}` while the player is at one of their homes, and what stands in it | home | needs |
| `belt` | `{on}` the seatbelt | hardcore | police-supremacy, traffic-stop |
| `bill` | `{from, what, amount, kind, offence}` a bill for the player. `kind`: `fine`, `medical`, `damage`, `car`, `licence`, `instalment`, `wage`, or none. `offence`: the `id` in the record it belongs to | 16 mods | economy |
| `bleeding_out` | `{guard, floor, down, left}` once a second. `guard`: the player lies on the ground first instead of dying; `floor`: do not take health below it; `down`: they lie there now, `left` seconds | bleeding-out | city-services, effects, hardcore, injuries, needs, police-supremacy |
| `body` | `{on, fit, cold, drunk, stress, look, blood, wet, dirt, chill, breath, recover, fists, heat, craving, power, stamina, lungs, ill, sore, heavy, awake, crash, hold, rhythm}` how the player is. What is switched off in *Needs* is `nil` | needs | 13 mods |
| `bounty_paid` | `{sum, stars, seconds}` somebody was caught | bounty | news |
| `calm` | `{by}` nerves: 0.1 calms a little, a number below 0 frays them | 9 mods | needs |
| `came_back` | `{x, y, z, running}` the player is back at their place | come-back | for your own mods |
| `car_life` | `{key, km, crashes, services, worth, model}` the life of the car the player sits in | car-care | car-trade, market |
| `car_life_ask` | `{}` asks for `car_life` | car-trade, market | car-care |
| `car_offers` | `{from, list = {{id, model, name, price, state, note, seller}, ...}}` used cars for sale | car-trade | market, phone |
| `car_taken` | `{id, from}` you sold this offer: it is taken off the list | market | car-trade |
| `car_wanted` | `{}` asks for `car_offers` | market, phone | car-trade |
| `case_closed` | `{id, title, ending}` a case is over | cases | for your own mods |
| `case_open` | `{id, title}` somebody has a story for the player: the next case comes sooner | bounty, conversations, phone, police-duty, taxi | cases |
| `chaos_started` | `{}` | chaos | news |
| `city_job_done` | `{}` | city-jobs | news, street-life |
| `clinic_done` | `{ok, name, price}` the answer to `clinic_take` | injuries | bleeding-out, city-services |
| `clinic_take` | `{from, fee}` brings the player to the nearest clinic | bleeding-out, city-services | injuries |
| `collection` | `{have, all, full}` how much of the album is there, and how many groups are complete | collector | planner |
| `community_done` | `{id}` the community service of this verdict is served | city-jobs | for your own mods |
| `contact_call` | `{from, id, act}` the player chose this answer of a contact of yours | phone | 20 mods |
| `contacts` | `{from, list = {{id, name, sub, say, acts = {{act, text, right, confirm, why}, ...}}, ...}}` people for the app Contacts. `why` makes an answer grey and says the reason | 20 mods | city-services, phone, rides |
| `contacts_ask` | `{}` tell your contacts now | city-services, phone, rides | 20 mods |
| `cooked` | `{from, what}` a meal from the player's own kitchen | needs | for your own mods |
| `courier_delivered` | `{}` | courier | news, street-life |
| `course_done` | `{from, points}` a driving course is done, and takes this many points away | licence, traffic-law | licence, traffic-law |
| `crew_add` | `{who, name, model, trade}` somebody wants to join the crew | friends, prison | crew |
| `crew_added` | `{who, ok, why}` the answer | crew | friends, prison |
| `crew_ask` | `{}` asks for `crew_list` | big-jobs, street-race | crew |
| `crew_called` | `{}` | crew | news |
| `crew_list` | `{members = {{name, model, trade, second, loyal, here, away}, ...}}` | crew | big-jobs, street-race |
| `crew_paid` | `{good, all}` a job is over: how it went, and whether everybody got their share | big-jobs | crew |
| `crew_race` | `{on}` a crew member drives with the player: the others stay away | street-race | crew |
| `critical` | `{}` the player will not make it without help | injuries | city-services |
| `cuffs` | `{who, from, on}` this person is in handcuffs, or no longer. So two mods never put them on the same person | city-traffic, conversations, partner, police-duty, police-supremacy, street-life | city-traffic, conversations, partner, police-duty, police-supremacy, street-life |
| `custody` | `{on, place}` the player serves a sentence | prison | bleeding-out, court, hospital, injuries, police-supremacy, traffic-stop |
| `date_add` | `{from, id, title, day, hour, at}` a date for the calendar. `day` counts the days of the game, `at` is a place `{x, y, z}` or missing | 15 mods | map-markers, phone, planner |
| `date_ask` | `{}` tell your dates again | map-markers, phone, planner | 12 mods |
| `date_drop` | `{from, id}` this date is off | 13 mods | map-markers, phone, planner |
| `date_due` | `{from, id, title, minutes}` a date is near, about six real minutes before | planner | for your own mods |
| `day_ask` | `{peek}` a line about today, please, as `day_line`. With `peek` it is only a look: do not begin a new count | better-life, city-services, come-back, home, phone | 20 mods |
| `day_line` | `{from, text}` one line for the news of the day | 25 mods | better-life, city-services, come-back, home, phone |
| `deed` | `{what, points, seen, who, from, day, hour, area, at}` something the player did, good or bad. `points` is what it does to their name. `seen`: `officer`, `witness`, `camera` or `nobody`; what nobody saw does not count. `{points}` alone is enough | 32 mods | hardcore, news, partner, planner, street-life |
| `description` | `{from, clothes, car}` bounty hunters know this about the player: true or false for each | bounty | wanted |
| `dialogue` | see [Conversations](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#conversations-for-missions-of-your-own) | for your own mods | conversations |
| `dialogue_choice` | `{id, step, choice}` see there | conversations | for your own mods |
| `dialogue_over` | `{id, how, choice}` see there | conversations | for your own mods |
| `dialogue_refused` | `{id, why}` see there | conversations | for your own mods |
| `dialogue_started` | `{id}` see there | conversations | for your own mods |
| `dialogue_stop` | `{id}` see there | for your own mods | conversations |
| `doc_do` | `{from, id, act}` the player pressed a button on a paper of yours | phone | 9 mods |
| `docs` | `{from, list = {{id, group, name, sub, tone, items, app, path}, ...}}` papers for the app Documents. `items` is the page, see below; an empty list takes yours away | 17 mods | licence, phone |
| `docs_ask` | `{}` tell your papers now | licence, phone | 17 mods |
| `dog_home` | `{on}` the dog stays at home | pet | home |
| `dog_trail` | `{x, y, z, from}` sends the dog ahead to this place | cases, police-duty | pet |
| `dog_trail_done` | `{from, ok}` it is there, or there is no dog | pet | cases, police-duty |
| `driving_style` | `{from, score, minutes}` how the player drives, 0 to 100 | traffic-law | for your own mods |
| `economy` | `{owe, late, points, score, broke, papers, licences, pay, cost, pays, balance, shops}` every few seconds. `pay` and `cost` are factors: multiply a wage by `pay`, or by `pays[your folder]` where it is there, and a price by `cost`. `papers`: `{licence, suspended, kind, allowed, registered, insured, gun, forged, forged_gun, mine, points}`, `licences`: `{car, boat, pilot, gun, points, suspended}` | economy | 23 mods |
| `event_running` | `{id}` a scene is running: start none beside it | 9 mods | city-traffic, come-back, conversations, injuries, street-life |
| `expense` | `{from, what, sum, kind, free}` money the player spent with your mod. `kind` sorts it: `invest`, `car`, `home`, `health`, `food`, `fun`, `law`, `way` or `dark`, else it is sorted by who sends it; `free` = you sent `untaxed` for the same money. *Economy* shows it under *Money at a glance*; for a firm of your own (*Small businesses* and some jobs) it comes off the tax, but not `invest` | 38 mods | economy |
| `fed` | `{food, drink, alcohol, kind, what}` the player ate or drank: 0 to 1 for each, all may be missing | friends, home, night-out, outdoors, prison | needs, partner |
| `fire_job` | `{on}` the player works for the fire service | city-jobs | city-services |
| `flash_answer` | `{}` the car ahead has seen the flash | city-traffic | for your own mods |
| `forged` | `{what}` the player has forged papers now: `car` or `gun` | backroom | economy, licence |
| `forged_found` | `{what}` they were found out and taken away | police-supremacy, traffic-stop | economy, licence |
| `friend_add` | `{name, model, who}` *Friends* gets to know somebody | conversations, night-out | friends |
| `friend_added` | `{who, ok}` the answer | friends | conversations, night-out |
| `gamehud_away` | `{}` a set of displays was chosen that stands in for the game's own: they go | better-life | gamehud |
| `groceries` | `{list = {{id, name, n}, ...}, where}` food was brought; `where` is `home` | market | home, needs |
| `guide_off` | `{from}` ends your `guide_to` | 22 mods | map-markers |
| `guide_to` | `{name, x, y, z, from, kind}` leads the player there | 32 mods | map-markers |
| `gun_wear` | `{from, shots, risk}` the gun in the player's hand: shots since it was cleaned, and how likely a shot jams, 0 to 4 in a hundred | hardcore | weapon |
| `harbour_done` | `{kind, stars}` an order at the harbour is finished | harbour | for your own mods |
| `headlines` | `{list = {{text, kind, area, day}, ...}}` once a minute: what the city talks about | news | conversations, economy, home, market, people-talk, phone, planner |
| `health_taken` | `{by}` your mod just took so much of the player's health itself: that was no hit. Send it while `bleeding_out` says `guard` | effects, hardcore, injuries, needs | bleeding-out |
| `homes` | `{value}` what the player's homes are worth together | home | economy |
| `hospital_ask` | `{id, from, who, ped, hurt, at, lying}` somebody needs a hospital. `who`: `player` or `person`, `ped` is `tostring` of the person, `hurt` 0 to 100, `at` the place. `lying`: the player cannot stand, so nobody is asked anything | bleeding-out, chaos, city-jobs, city-services, city-traffic, hardcore, injuries | city-jobs, hospital |
| `hospital_bill` | `{amount, ours}` or `{sum}` what the hospital wants after a death; with `ours` *Hospital* sends the bill itself | hardcore, hospital, injuries, prison | hardcore, hospital |
| `hospital_state` | `{id, state, who, place, cost, billed, care}` the answer: `none`, `coming`, `loading`, `driving`, `arrived`, `treated`, `over`; for somebody `lying` also `lifting` and `dark`, when they are moved. With `billed` the bill is on its way already | hospital | bleeding-out, city-jobs, city-services, city-traffic, hardcore, injuries |
| `hospital_stop` | `{id}` whoever asked does not need the ambulance any more | bleeding-out | hospital |
| `income` | `{from, what, sum, kind, cost}` money the player earned with your mod, told when it is paid. `kind`: `wage`, `shop`, `sale`, `rent`, `prize`, `gift` or `dirty`; `cost`: what the thing had cost them. *Economy* reckons the tax from it | 31 mods | economy, hardcore, home, news, planner, probe |
| `indicators` | `{side}` the player set an indicator | for your own mods | traffic-law |
| `job_ask` | `{}` what work do you have? Answer with `job_offer` | conversations, map-markers, news, phone, planner, work | 11 mods |
| `job_offer` | `{from, id, title, pay, minutes, place, at, need, rank, ranks, ok, why}` one offer. With `ok = false` it is shown with the reason `why` | 11 mods | conversations, economy, map-markers, news, phone, planner, work |
| `job_over` | `{from, id, title, pay, good, stars, minutes}` once for each job, done or broken off. `stars` 0 to 5 | 12 mods | dashboard, economy, map-markers, news, partner, planner, work |
| `job_take` | `{from, id}` start it, as if the player had pressed your row | conversations, news, phone, planner, work | 13 mods |
| `known` | `{list = {{id, name, model, place, hour, note, mood}, ...}}` people the player knows | conversations | partner, planner, prison, rides |
| `known_add` | `{from, who, name, model, note}` the player got to know somebody | 9 mods | conversations |
| `known_ask` | `{}` asks for `known` | planner, prison, rides | conversations |
| `licence` | `{kinds, classes, need, allowed, points, limit, till, id_card, name, card, forged, lesson, probation, suspended}` every ten seconds. `kinds`: `{car, boat, pilot, gun}`, each `valid`, `none`, `suspended` or `expired`. Nobody tells it: everything counts as valid | licence | 10 mods |
| `licence_ask` | `{}` asks for `licence` | traffic-stop | licence |
| `licence_set` | `{points, suspend, kind, why}` points for the licence, or `suspend` days without it | court, police-supremacy, traffic-law, traffic-stop | licence |
| `loot` | `{id, what, value, from}` something that wants a buyer. No `loot_taken` within 1.5 s: sell it yourself | big-jobs, pet | backroom |
| `loot_taken` | `{id}` it has a buyer | backroom | big-jobs, pet |
| `made_good` | `{}` the player paid the damage of an accident | city-traffic | police-supremacy |
| `mail` | `{from, sender, subject, text, app, path}` a letter for the app Mail. `app` and `path`: what its button opens | 21 mods | phone |
| `marked_person` | `{from, who, name, kind}` this person gets a mark of its own: `hunter` or `target` | bounty | enemy-bars, threat-arrows |
| `medicine` | `{cold}` so many hours without a cold | friends, home, hospital, injuries | needs |
| `money_goal` | `{from, text, sum}` something the player could save for | business, home | economy |
| `money_goal_ask` | `{from}` asks for `money_goal` | economy | business, home |
| `news` | `{text, kind, big, area, from, day, hour}` a line for the paper. `kind`: `crime`, `police`, `traffic`, `job`, `sport`, `people`, `weather` or `city` | 25 mods | city-services, economy, home, news, phone, planner |
| `night_ask` | `{}` who comes along tonight? | night-out | friends |
| `night_friends` | `{list = {{name, model, v, job, likes}, ...}}` the answer | friends | night-out |
| `night_on` | `{on, names}` an evening out has begun or is over | night-out | friends |
| `night_over` | `{names, good, what}` how it was, for the friends who were there | night-out, outdoors | friends |
| `offence` | `{id, from, what, grade, seen, evidence, who, fine, area, day}` something for the police record. `grade` 1 to 3, `evidence` 0 to 100. More when it fits: `key`, `due`, `photo` | 14 mods | court, news, planner, police-supremacy |
| `own_arrest` | `{from, level, fine, ride, talk, officer}` the player gave up; see the table below | police-supremacy, traffic-stop | city-services, police-supremacy |
| `own_arrest_end` | `{how}` what came of it: `fine` or `prison` | police-supremacy, traffic-stop | city-services, friends |
| `own_arrest_state` | `{state, ...}` how far it is | city-services | 9 mods |
| `own_arrest_stop` | `{}` calls it off | police-supremacy, traffic-stop | city-services |
| `paper_shown` | `{from, kind, state, forged, card, name, points}` the player holds out a paper | licence | traffic-stop |
| `partner_called` | `{}` | partner | news |
| `person_said` | `{what, voice, mood, who}` somebody on the street answered the player | people-talk | conversations |
| `pet_called` | `{}` | pet | news |
| `phone_answer` | `{from, id, answer, missed, late}` what the player said to your call | phone | car-trade |
| `phone_call` | `{from, id, name, text, voice, answers = {{id, text, right, why}, ...}, seconds}` rings the player. `voice` is for the mailbox when they do not answer | car-trade, phone | phone |
| `phone_rings` | `{from, id}` it rings | phone | car-trade |
| `photo` | `{what, who, x, y, z, area, mark, near, name}` a picture was taken: what is in the middle of it, and where | photo-mode | big-jobs, outdoors |
| `photo_on` | `{}` | photo-mode | court, news |
| `place_find` | `{["for"], kinds, from, to, most, words}` looks for real places; see the table below | 20 mods | map-markers |
| `place_found` | `{["for"], list = {{name, kind, what, x, y, ground, open}, ...}}` the answer | map-markers | 20 mods |
| `places` | `{from, list = {{name, x, y, z}, ...}}` places of yours, up to 24 | business, home, hospital, injuries, market, street-life, street-race | 10 mods |
| `places_ask` | `{}` tell your places now | 10 mods | business, home, hospital, injuries, market, street-life, street-race |
| `points` | `{points}` points for the licence, from a mod that knows only *Economy* | city-traffic, police-supremacy, traffic-law, traffic-stop | economy, licence |
| `points_gone` | `{points}` so many points are taken away | backroom, friends, traffic-law | economy, licence |
| `police_arrest` | `{}` the player arrested somebody as an officer | police-duty | bounty, news, street-life |
| `police_called` | `{from}` the next star comes from a call and not from a deed on the street: no witness is asked | backroom, big-jobs, conversations, traffic-stop | police-supremacy |
| `police_supremacy` | `{}` this part is running | police-supremacy | backroom, economy, hardcore, licence |
| `prison_answer` | `{yes}` serves the sentence, or pays | prison | police-supremacy, traffic-stop |
| `prison_offer` | `{from, fine, home}` asks the player: prison or the fine? | police-supremacy, traffic-stop | police-supremacy, prison |
| `race_recording` | `{}` | street-race | news |
| `record` | `{from, open, count, warrant, probation, last = {{id, what, grade, day, area, state}, ...}}` the police record. `state`: `open`, `paid`, `court` or `closed`; `probation`: days left | court, police-supremacy | 10 mods |
| `record_ask` | `{}` asks for `record` | cases, court, prison, status, traffic-stop, wanted | court, police-supremacy |
| `record_set` | `{id, state}`, `{warrant}` or `{probation}` changes it | cases, court, economy, police-supremacy, prison, traffic-stop | court, police-supremacy |
| `reputation` | `{value}` the name of the player where they are, 0 to 100 | street-life | business, city-traffic, conversations, night-out, planner |
| `ride` | `{state, name}` the cab for `ride_ask`: `ordered`, `riding`, `done` or `off` | rides | news, night-out |
| `ride_ask` | `{name, x, y, z, who, class}` a cab for the player to this place | night-out | rides |
| `ride_for` | `{name, home, place}` the player sent somebody a cab | rides | for your own mods |
| `road_limit` | `{limit, road}` once a second, in metres a second: from where on it is too fast, and what the sign says | traffic-law | cruise-control, police-supremacy |
| `rules` | `{step, parts}` the hardcore rules in force; `step` 0: none | hardcore | economy, firefights, injuries, needs, police-supremacy |
| `service_ask` | `{id, from, kind, at, text}` asks for a vehicle with somebody: `tow`, `mechanic`, `delivery`, `collector`, `patrol` or `ambulance` | 11 mods | city-services |
| `service_done` | `{id}` they may leave | 9 mods | city-services |
| `service_state` | `{id, state, ped, text}` the answer, at once: `none` (nobody is free, do it without) or `coming`, then `near`, `here`, `working`, `gone`. From `near` on `ped` is `tostring` of the person | city-services | 9 mods |
| `slept` | `{hours, good, place}` the player slept | home, hospital, outdoors | injuries, needs, partner, planner |
| `stage_people` | `{from, n}` how many people this mod has standing around, so that all mods together stay within a few | 35 mods | every mod with a scene |
| `stop_ask` | `{id, from, what, key, why, fine, grade, who, officer}` the police saw something at the wheel: stop the player? | police-supremacy, traffic-law | traffic-stop |
| `stop_state` | `{id, state, result, fled}` the answer: `none`, `coming`, `talk` or `over`. `result`: `warning`, `ticket`, `arrest`, `bribed` or `fled`. No answer within a second: do it yourself | traffic-stop | licence, police-supremacy, traffic-law |
| `suspect_drop` | `{who}` you give up; see the table below | bounty, city-traffic, conversations, partner, police-duty, police-supremacy, street-life | city-services |
| `suspect_ready` | `{who, from, mine, loose}` a patrol car fetches this person | bounty, city-traffic, conversations, partner, police-duty, police-supremacy, street-life | city-services |
| `suspect_state` | `{who, state, text}` the answer | city-services | bounty, city-services, city-traffic, conversations, partner, police-duty, police-supremacy, street-life |
| `talk_choice` | `{who, text, at, to}` see [Talking to people](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#talking-to-people-lines-and-answers-of-your-own) | conversations | for your own mods |
| `talk_fact` | `{name, value, who}` see there | for your own mods | conversations |
| `talk_lines` | `{from, words, text}` see there | for your own mods | conversations |
| `talk_open` | `{who, kind, name, mood}` see there | conversations | planner |
| `talk_over` | `{who, how, mood, turns}` see there | conversations | for your own mods |
| `talk_say` | `{who, moment}` see there | people-talk | conversations |
| `talk_start` | `{who, moment}` see there | for your own mods | conversations |
| `talked` | `{what, mood, first, who, from}` the player said something to somebody. The menu tells it, too | conversations, people-talk | conversations, people-talk, planner, street-life |
| `taxi_boarded` | `{}` | taxi | news, street-life |
| `taxi_firm` | `{open, drivers}` the player's own taxi firm | taxi | rides |
| `taxi_firm_ask` | `{}` asks for `taxi_firm` | rides | taxi |
| `title` | `{from, title}` the player has earned a title | home, planner | for your own mods |
| `traffic_offence` | `{what}` the player broke a traffic rule, seen or not | traffic-law | air-service, city-jobs, courier, harbour, planner, police-supremacy, taxi |
| `train_on` | `{}` | train-driver | news |
| `trip` | `{from, to, metres, seconds, work, car, total}` a drive for the logbook | dashboard | economy, planner |
| `uninvited` | `{from}` this mod came to the player without being asked: the others wait a while | 17 mods | every mod with a scene |
| `untaxed` | `{amount, what}` money that came or went and is no income, so that nobody taxes it | 15 mods | economy |
| `verdict` | `{from, id, what, result, sum, days, minutes}` `result`: `free`, `fine`, `community`, `probation`, `driving_ban`, `course` or `prison` | court | city-jobs, licence, news, planner, police-supremacy, prison, traffic-law |
| `washed` | `{}` the player had a shower | home | needs, planner |
| `web_ask` | `{}` tell your page now | phone | 10 mods |
| `web_do` | `{from, id, act, dir}` the player pressed something on your page | phone | 10 mods |
| `web_site` | `{from, id, name, about, items, pages}` a page of yours in the Browser of the phone, see below | 10 mods | phone |
| `with` | `{from, kind, n, seats, names}` who is with the player: `crew`, `partner`, `friend` or `pet`, and how many seats of a car they need | crew, friends, night-out, partner, pet | 10 mods |
| `with_ask` | `{}` asks for `with` | cases, come-back, people-talk, planner, police-duty, prison, rides, threat-arrows | crew, friends, night-out, partner, pet |
| `work` | `{reliability, ranks}` every ten seconds: how reliable the player is, 0 to 100, and their rank in each job | work | economy |
| `world_event_done` | `{kind}` an event on the street went well | city-traffic, street-life | news |
| `wounds` | `{count, open, bleed, leg, arm, dizzy, sway, kind, at}` the player's wounds | injuries | 9 mods |
<!-- events:end -->

## Talking to people: lines and answers of your own

A short right click on somebody opens a conversation. The part *Conversations* of Better Life runs it: it knows who they are, how they feel about you, the hour and the weather, and picks the line that fits best.
There are two ways to have a say in it.

**Take somebody over.** `vh.on_talk(fn)` asks your mod first. Answer `true` for people of your own only:

```lua
vh.on_talk(function(ped)
  if ped ~= seller then return false end
  vh.talk{ped = ped, name = "Seller", text = "Fresh oranges!", options = {"Two, please", "No, thanks"}}
  return true
end)
```

**Add lines.** Everything people say stands in text files, and your mod adds some with the event `talk_lines`:

```lua
vh.emit("talk_lines", {from = "Boats", words = {"festival"}, text = [[
@ask
> Where can I rent a boat? | once -> boats_rent
@boats_rent
* | At the marina, if you have the money
fisher | Mine isn't for rent. And she leaks
rain | In this weather? Ask me tomorrow | mood-1
festival | All of them are taken, it's the festival
  > What a pity | -> back
  > I'll pay double | do=give:50 right=$50 -> boats_yes / no_money
@boats_yes
* | Now you're talking! Pier four, ask for {name} | set=named event=boat_rented end
]]})
```

`from` is the name of your mod, the text at most 60,000 bytes. Sending it again replaces your lines, without `text` they are gone. Do this in `vh.on_stop`.

| In the text | |
|---|---|
| `# ...` | a note |
| `@name` | a **moment**: all lines below belong to it. `@ask` is there already (what one can ask), so a new answer there stands among the others. `@name new` takes the place of what others wrote for this moment |
| `when \| what they say \| what it does` | a line. The last part may be missing |
| `> answer \| what it does` | an answer the player can give. Set in below a line it belongs to this line, at the start of a moment it is always offered |
| `>~` | one of several answers of this kind, two of them at a time |
| `> [night] answer` | offered only then |

**When.** Words with blanks between them, all have to be true: `rain !night tourist/beach mood>=2`. `!` turns one round, `a/b` is one or the other, `*` is always. Of the lines that are true the one with the weightiest words wins, those not heard lately first.

- who they are: `tourist`, `beach`, `party`, `rich`, `office`, `street`, `poor`, `rural`, `sport`, `artist`, `driver`, `worker`, `shop`, `crook`, `gang`, `police`, `guard`, `medic`, `fire`, `soldier`, `fisher`, `biker`, `man`, `woman`, `old`, `young`
- how they are: `easy`, `nervous`, `hot`, `chatty`, `quiet`, `angry`
- between you: `new`, `again`, `named`, `friend`, `along`, `likes`, `dislikes`, `scared`, and the numbers `mood`, `fear`, `turns`, `met`
- what they do: `busy`, `phoning`, `filming`, `smoking`, `drinking`, `eating`, `sitting`, `leaning`, `fishing`, `dancing`, `sunbathing`
- what you did to them: `bumped`, `aimed`, `held`, `saved`, `honked`, `insulted`, `threatened`, `robbed`, `paid`, `helped`
- you: `wanted`, `bleeding`, `hurt`, `bloody`, `dirty`, `wet`, `drunk`, `badge`, `masked`, `famous`, `feared`
- the world: `rain`, `morning`, `day`, `evening`, `night`, `late`, `weekend`, `crowd`, `alone`, `trouble`, and the number `hour`
- your own: name them in `words` and set them with `vh.emit("talk_fact", {name = "festival", value = true})`, for one person with `who = tostring(ped)`

**What it does.** `mood+1`, `fear+1`, `patience-1` · `say=greet` a line of the game's voice · `do=...` what they do, two with `+` between them: `face`, `leave`, `flee`, `fight`, `hands_up`, `wait`, `follow`, `part`, `call`, `crowd`, `give:50` (your money for them), `take:5-40`
(theirs for you) · `set=word` true for this person from now on · `event=name` tells the other mods · `right=$50` beside an answer · `once` · `danger` red · `forgive` · `end` the conversation is over · `-> moment` what comes next, `-> moment / other` when `do=` may fail.

In a line `{name}`, `{street}`, `{area}` and `{time}` are filled in. What cannot be read is left out, and the log says why. The player's own lines stand in `my_lines.txt` in the folder of the part, in the same form.

| Event | |
|---|---|
| `talk_start` `{who, moment}` | begins a conversation with somebody at this moment |
| `talk_say` `{who, moment}` | they say one line of this moment, without a conversation |
| `talk_open` `{who, kind, name, mood}` | you hear: one has begun |
| `talk_choice` `{who, text, at, to}` | you hear: the player chose this answer |
| `talk_over` `{who, how, mood, turns}` | you hear: it is over |

## Conversations: for missions of your own

For a story you want the same words each time. Send the steps with the event `dialogue`, and *Conversations* plays them:

```lua
vh.emit("dialogue", {id = "keys", name = "Rosa", who = tostring(ped), steps = {
  {say = "greet", text = "You are late."},
  {text = "Do you have the keys?", choices = {
    {id = "yes", text = "Here they are", go = "good"},
    {id = "no", text = "Not yet", go = "bad"}}},
  {label = "good", text = "Then let's go.", gesture = "come", go = "end"},
  {label = "bad", text = "Come back when you do.", gesture = "leave", go = "end"},
}})

vh.on("dialogue_over", function(_, v)
  if type(v) == "table" and v.id == "keys" and v.how == "done" and v.choice == "yes" then vh.notify("On we go") end
end)
```

`who` is a person, a place `{x, y, z}` (whoever stands nearest to it), or missing: the nearest person. All fields of a step may be left out:

| Field | |
|---|---|
| `text` | what is said, on the panel. New sentences are shown, never spoken |
| `who` | `"them"` (when left out) or `"you"` |
| `say` | a line of the game's own voice with it, see `vh.lines` |
| `gesture` | `turn`, `wait`, `come`, `hands_up`, `cheer`, `phone`, `arms`, `leave` or `flee` |
| `wait` | milliseconds: how long the text stands, or a pause without a text |
| `choices` | one to nine answers `{text, id, go, say, right, danger, why}` |
| `label`, `go` | a name for a step, and where to go on; `go = "end"` ends it |
| `emit` | tells this event when the step begins, with `{id, step}` |

At most 200 steps, one conversation at a time, none during a mission of the game.

| Event | |
|---|---|
| `dialogue_started` `{id}` | it runs |
| `dialogue_refused` `{id, why}` | it does not, and why |
| `dialogue_choice` `{id, step, choice}` | for each answer |
| `dialogue_over` `{id, how, choice}` | once at the end. `how`: `done`, `closed`, `timeout`, `gone`, `scene` or `stopped`. **Only `done` with the right `choice` is a yes** |
| `dialogue_stop` `{id}` | you send it: ends the conversation |

[examples/small-mission](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/small-mission/README.md) is a whole small job built on it. To play conversations without Better Life, copy `dialogue.lua` out of the part's folder into your mod; its head says how.

## Errors, limits and giving back

**An error ends the mod**, wherever it happened, and only this one. All others go on. The player gets a short message, the page and the log name file, line and the way there. After that nothing of the mod runs until it is loaded again;
what still calls a function that reaches the game gets the error *this mod is off*. `pcall` catches errors you expect.

| Limit | |
|---|---|
| memory of a mod | 64 MiB |
| work in one call | 50 million steps of Lua, then the mod is *stopped: too much work in one go*. Long before that the game stutters |
| pages, rows of a page, texts of a choice | 100, 2,000, 2,000 |
| timers and waiting functions | 1,000 |
| listeners | 1,024 |
| events in one tick | 1,024 for all mods, the rest is dropped |
| value of an event | 32 KiB as JSON |
| value in the store, the whole store | 2 MiB, 4 MiB |
| tables inside tables (store, events, JSON) | 64 deep |
| prompts, lines of jobs | 16, 24 |

When the mod is loaded while another program holds one of its files, it waits for the file and starts by itself. A `store.json` that cannot be read is kept as `store.json.bad`, and the mod starts with an empty store.

### Giving back

When a mod ends, its pages, keys, timers, markers, meters, panels and phone apps go by themselves. **What you did to the game stays**: cars, people, weapons, clothes, settings of the game, a frozen car. Put that back in `vh.on_stop`:

```lua
local car, frozen

vh.on_stop(function()
  if frozen then vh.native("ENTITY::FREEZE_ENTITY_POSITION", vh.native("PLAYER::PLAYER_PED_ID"), false) end
  if car then vh.release(car) end      -- deleted when nobody looks
end)
```

It runs once, also after an error, and may still call everything but should be short. Several are allowed; when one fails, the rest is left out.

Be kind to the player's save: no wanted level, no death and no move to another place without a question, nothing during missions (`vh.mission()`), and money only for something the player did.

## Testing a mod

A `test.lua` beside `main.lua` presses the rows of your mod and looks at what it does, without the game and in a second. How to write and run it: [mod-tests.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/mod-tests.md). `tools/pack-mod.ps1` runs it and packs the mod into a zip for others.

## Licence and credits

You may write mods for VINCØ and give them away free of charge. What holds for them is permission 3 in [LICENSE-EXPLAINED.md](https://github.com/BattleOnTheRock/VINCO/blob/main/LICENSE-EXPLAINED.md#permissions-beyond-the-licence): a mod that contains our code or our examples has the licence of VINCØ,
PolyForm Noncommercial 1.0.0. When you pass such a mod on by itself, put the address of the licence and this line into it:

```
https://polyformproject.org/licenses/noncommercial/1.0.0
Required Notice: Copyright (c) 2026 BattleOnTheRock (https://github.com/BattleOnTheRock/VINCO)
```

The idea of this interface and the names of its first functions come from ViceHook by Ethan Aldrich; mods written for it go on working. The names of the natives come from the GTA VI NativeDB by modpapi and its contributors, and Lua from PUC-Rio.
Who else inspired VINCØ stands in [CREDITS.md](https://github.com/BattleOnTheRock/VINCO/blob/main/CREDITS.md), what is included from others in [NOTICE.md](https://github.com/BattleOnTheRock/VINCO/blob/main/NOTICE.md).

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
