# Lua mods

VINCØ loads Lua mods from `mods\scripts` (one folder each, `main.lua` + `manifest.ini`). The release brings these built-in mods, all **off** until you switch them on in *MODS › Library*; all are in testing.

| Mod | Folder | What it does | Spec |
|---|---|---|---|
| Air service | `air-service` | Orders for a helicopter or a plane that *you* fly. Everything is on the mod's panel: *MODS > Library > Air service > Open settings*. | – |
| Arena | `arena` | Waves of opponents, *where you want them*: go to a quiet place and press *Start here* on the mod's panel. | – |
| Better Life | `better-life` | Several small mods in one, for a more real and more comfortable game. Each part has its *own switch* on the mod's panel. | [`mods.route-arrows`](Feature-specifications#modsroute-arrows) |
| Big jobs | `big-jobs` | Three targets of our own for you and your crew: crates, a courier truck, a safe. $8,000 to $30,000, less while Economy balances the money. Once in three game days, with two hours of play in between. | – |
| Bounty | `bounty` | The police set a price on your head, and *you* get it if you escape. | – |
| Cases | `cases` | Small crime stories to solve. *Every two game days* somebody gets in touch: say yes, or not now. Or start one on the mod's panel. | – |
| Chaos | `chaos` | Disasters for sandbox fun: *tornado, black hole, meteor shower* and *earthquake*. | – |
| City careers | `city-careers` | Five careers to live on: *postal worker*, *process server*, *security guard*, *refuse collector* and *lorry driver*. Pick one here or on the *Job board* on your phone. | – |
| City hack | `city-hack` | Your phone gets into things that have a signal: *cars* in front of you and *cash machines* beside you. | – |
| City jobs | `city-jobs` | Work for the city as *firefighter, paramedic, bus driver* or in the *breakdown service*. Choose the job on the mod's panel and press *Start work*. A shift is four hours of the game and ends with a sheet. | – |
| Collector | `collector` | Shows how many cards, treasures, books, magazines, notes and valuables are *in your bag*. What you *once had* stays ticked, sold or not. | – |
| Come back here | `come-back` | After a load the *menu* takes you to where you saved, at once and without a key. | – |
| Courier jobs | `courier` | Bring parcels to people before the time runs out. Everything is on the mod's panel: *MODS > Library > Courier jobs > Open settings*. | – |
| Crew | `crew` | Your own group of up to *four people* who keep their names, looks, guns and a *trade* each. They work for you. | – |
| Doors | `doors` | Stand before a door and you can *unlock* or *lock* it. | – |
| Film | `film` | Smooth camera rides for your own clips. Your recording program does the recording: OBS, Windows or NVIDIA. | – |
| Firefights | `firefights` | Three profiles for how a gun fight plays: Film (they miss a lot, you last), Street (even), Serious (a few hits end it). | – |
| Harbour jobs | `harbour` | Work on the water. Everything is on the mod's panel: *MODS > Library > Harbour jobs > Open settings*. | – |
| Hits and falls | `hit-reactions` | People around you react to *where* they are hit and from which side. | – |
| Match day | `match-day` | An invented football league with *six clubs* and a season of ten rounds. They play at the four stadiums of the map, Wednesdays at 19:00 and Saturdays at 15:00. | – |
| My boat | `my-boat` | Buy a boat at a *marina* and it is yours. Jason and Lucia each have their own. | – |
| My plane | `my-plane` | Buy a plane or a helicopter in the app *Hangar* on your phone, or on this page. Jason and Lucia each have their own. | – |
| Outbreak | `outbreak` | *Save by hand first*, then nothing can be lost. The game may save by itself while the mode runs. | – |
| Partner | `partner` | Somebody to live with: they stay with you, fight for you, drive you, and have a *mood* of their own. | – |
| Pet dog | `pet` | Your own dog: it follows you, rides along, fetches, learns *tricks* and defends you. | – |
| Photo mode | `photo-mode` | Freezes the world and gives you a free camera for a good picture. And it pays: magazines, estate agents and a racing team buy pictures. | – |
| Police duty | `police-duty` | Be the police: the radio sends you after suspects. Switch *On duty* on in the mod's panel, or press *Call me now*. Every key of this mod is yours to set there. *The duty desk* shows calls, shift and duty book in one window. | – |
| Game probe | `probe` | For testers. It asks the game for values and writes the answers to the log, and it has a row for each open question. | – |
| Strange Leonida | `riddles` | Eight old tapes of a radio show, *eight riddles*. Each one describes a real place of the map. There is no arrow and no distance. | – |
| Sandbox guns | `sandbox-guns` | Three toys for your weapon: *ragdoll*, *freeze* and *gravity*. Pick one on the mod's panel. | – |
| Speed records | `speed-records` | Just drive, at the wheel yourself: the mod keeps your best speed, sprint, quarter mile, braking distance and longest jump, for *every model*, *every class* and the fastest *streets*. | – |
| Street race | `street-race` | Race alone or against up to five *rivals*. *Fair opponents*: how fast they are is settled before the start and never looks at you; the page says how *strong* each one is. They make mistakes, the weaker the more. | – |
| Taxi fares | `taxi` | Drive people around the city and get paid. Everything is on the mod's panel: *MODS > Library > Taxi fares > Open settings*. | – |
| Train driver | `train-driver` | Drive the city's trains yourself. | – |

# Lua API reference


[← VINCØ](https://github.com/BattleOnTheRock/VINCO/blob/main/README.md)

A Lua mod is a folder with a text file. It can put rows into the menu, call the functions of the game, make cars and people, draw on the screen, keep things
over a restart and talk to other mods. No compiler, no restart of the game. This page is for you if you have never written one, and the place to look things up later.

**Contents:** [Your first mod](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#your-first-mod-in-five-minutes) · [The folder](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-folder-of-a-mod) · [Permissions](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#permissions) · [When your code runs](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#when-your-code-runs) ·
[Values](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#values) · [Calling the game](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#calling-the-game) · [All functions](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#all-functions) · [Settings](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#settings) · [Bundles](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#bundles-one-mod-in-parts) · [Versions](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#versions-of-the-interface) · [Events](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#events) · [Talking to people](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#talking-to-people-lines-and-answers-of-your-own) ·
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
[examples](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/README.md) has one small mod for each of the other things: settings, a conversation, a job, an app on the phone, markers, a prompt, mods that talk to each other, a bundle, a shop with a screen of its own. [Write your first role play mod](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/first-mod.md) goes through one step by step, and [lua-reference.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-reference.md) has every function with an example.

## The folder of a mod

`mods\scripts\<folder>\` with a `main.lua` in it is a mod. A folder whose name begins with a dot is left out.

| File | |
|---|---|
| `main.lua` | needed. Text in UTF-8, at most 4 MiB |
| `manifest.ini` | who made it and what it may do, see below. May be missing, but should not |
| `store.json` | written by VINCØ: what your mod keeps with `vh.store`. Never put it into a download |
| `settings.json` | written by VINCØ: what the player chose in `vh.settings`, and which parts of a bundle are on. Never put it into a download, either |
| `parts\<id>\main.lua` | the parts of a [bundle](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#bundles-one-mod-in-parts) |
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
permission_reasons = natives: reads how fast you drive | spawn: puts the car you ordered at the kerb
requires = better-life >= 1.0.0, my-library
conflicts = another-mod
load_after = map-extras
api = 1.1
summary = What it does, in one sentence
```

The library also reads `category` (Life, Driving, Jobs, World, Displays, Tools or More), `status` (`confirmed`, `testing` or `experimental`) and `needs` (what else has to be
there, in your words, with commas between them). Versions are three numbers with dots, each 0 to 255. Keys nobody knows are skipped.

`id` names your mod for others: letters, digits, `-`, `_` and dots inside, at most 64. Without it the name of the folder counts. Two folders with the same `id` never run together: the first one that is switched on does, and the library says so beside the other.

**What it wants of other mods**, all in testing:

| Line | |
|---|---|
| `requires` | mods it cannot be without, by `id`, with `>= version` when it has to be new enough. They are loaded before yours. One that is missing, too old, off or stopped by an error keeps yours off, and the library says which and what to do. When it is only switched off, yours **waits**: it starts by itself once the player switches the other on, and stops with it |
| `conflicts` | mods it must not run together with. The one that is loaded first runs, the other says why it does not |
| `load_after` | mods that are loaded before yours if they are there. Nothing happens when they are not |
| `api` | the [version of the interface](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#versions-of-the-interface) your mod was written for. With an older VINCØ it stays off and says so |

Mods are loaded in the order of the names of their folders, or in the one the player has set, except where `requires` or `load_after` say otherwise: see [The order of loading](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-order-of-loading). Mods that need each other in a circle all stay off, and the message names the circle.

A mod is a folder, no more: nothing is ever downloaded, and `requires` looks for nothing on the network. Say in your README where the player gets the other mod.

`min_vicehook` is the line of mods that were made for ViceHook, which had this Lua interface first. VINCØ offers the functions ViceHook had up to 0.12.0. When a manifest has both lines, `min_vinco` counts.

### The order of loading

The player can number the mods under *MODS › Library › Order of loading*. It is in testing. Without that the order is the one of the names of the folders, compared by the codes of their letters: the same every time. The list is kept in `VINCO_ModOrder.txt` beside the menu, one folder a line, and is
read again before every loading. A mod that is not in it, because it came later, stands at the end.

What a manifest says always wins over the number: `requires` strictly, and `load_after` unless mods ask for each other in a circle, then one of these lines is passed over. The page tells the player why your mod does not stand where they put it. So write down what you depend on, and never count on a folder name
or on where your mod happens to stand.

| The order decides | It does not decide |
|---|---|
| whose `main.lua` runs first | what `requires` demands |
| who comes first in every tick: `vh.after`, `vh.every`, `vh.on_frame` | which of two folders with the same `id` counts: the one that is called like the id, else the first by name |
| who hears an event first. Everybody hears it | the lists of the library |
| who is asked first when the player talks to somebody. The first mod that takes the person has them | the parts of a bundle: they keep their own order inside it |
| which of two mods with `conflicts` runs: the one that is loaded first | what your mod has saved |
| who wins when two write the same value in one tick: the later one. What a later one draws lies on top | mods that are not made in Lua: they start once, right after the Lua mods, and are numbered among themselves only |

The order counts for everything from one loading to the next. A mod that is switched off and on in between, or that waited for another one, keeps its place. *Load again in this order* loads all mods anew, as *Reload all mods* does, and needs no restart of the game.

### Permissions

`permissions` names the groups of functions your mod uses. The player sees them in the library. `permissions = none` is right for a mod that needs none of them.
A function of a group you did not name raises an error that tells you what to add.

**The player has the last word** (in testing). A mod that is not one of VINCØ's own has a page *What it may do* in the library: what it wants, why, and a switch for each group.
VINCØ knows its own mods by their files, not by the name of a folder or of an author: one of them with a changed, an added or a missing file counts as a mod from somebody else,
its page says so, and it stays off in a safe start, until its files are whole again. If you change a built-in mod in the source, build again: the build writes the list of these files into the program.

- **With the line** the mod runs at once with what it names, and is marked *Asks you* until the player has looked at it.
- **Without the line** it gets none of the groups and **waits** until the player has answered once. VINCØ reads in its files which groups it seems to use and offers those. That is how mods made for ViceHook go on working.
- **An update that wants more** than the last version gets only what was allowed before, until the player says yes to the rest.
- What was said is kept with the content of the mod, so a folder with another name is known again. It can be changed at any time, and the page shows what the mod really used since the game started.

`permission_reasons` is what the player reads beside each group: `group: why`, with `|` between them, 200 characters each. Say what for, in their words: *pays you for a ride*, not *needs cash*.

**When the answer is no**, the function is an error your mod can catch: *the player has not allowed this mod "cash"*. Ask first, and leave out only what does not work without it:

```lua
if vh.allowed("cash") then
  vh.cash_add(150)
else
  vh.notify("Done! There is no pay, because you have not allowed it")
end
```

| Group | What it allows | Functions |
|---|---|---|
| `look` | reads from the game, changes nothing | `vh.weapon`, `vh.wears`, `vh.outfit`, `vh.road_near`, `vh.ray`, `vh.model_size`, `vh.water_at`, `vh.paint_colour`, `vh.speaking`, `vh.last_line`, and `vh.native` for functions whose name says that they only ask (`GET_`, `IS_`, `HAS_`, `DOES_`, `ARE_`, `CAN_`, `COUNT_`), and `PLAYER::PLAYER_PED_ID` |
| `police` | changes the wanted level and the police | `vh.native` for those functions |
| `world` | changes the clock and the weather | `vh.native` for those functions |
| `natives` | calls every function of the game. `look`, `police` and `world` are parts of it | `vh.native`, `vh.adopt`, `vh.throw`, `vh.hands_up`, `vh.go_limp`, `vh.anim_play`, `vh.say`, `vh.hush`, `vh.door_lock`, `vh.place_open`, `vh.horn`, `vh.hazard_lights`, `vh.wear_uniform`, `vh.wear_own`, `vh.face_picture`, `vh.hold_lights`, `vh.hold_camera`, `vh.play_camera` |
| `spawn` | makes and deletes vehicles, people and things, gives weapons, changes vehicle parts | `vh.spawn_vehicle`, `vh.spawn_ped`, `vh.spawn_object`, `vh.ask_object`, `vh.asked_object`, `vh.give_weapon`, `vh.add_part`, `vh.remove_part`, `vh.delete`, `vh.release`, `vh.take_back` |
| `bag` | puts things into the player's bag and takes them out | `vh.give_item`, `vh.take_item` |
| `cash` | moves money. `bag` is a part of it | `vh.cash_add`, `vh.cash_take`, `vh.bank_add`, `vh.bank_take` |
| `files` | reads and writes files in the mod's own folder | `vh.read_file`, `vh.write_file` |
| `menu` | uses rows of the menu, never risky ones or those with a question | `vh.row`, `vh.widget_look` |

Name the small group when it is enough: a mod that asks for `look` is easier to say yes to than one that asks for `natives`. `look`, `police`, `world` and `bag` are known since interface 1.1; a mod for VINCØ 1.0 names `natives` and `cash`.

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
events of the last tick ........ vh.on              all mods in the [order of loading](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-order-of-loading)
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
Where a name says something else than the function does, the native has one of ours, which begins with **VINCO_**: `MISC::VINCO_SET_GROUND_WETNESS` for what lists call SET_WIND_DIRECTION. The old name goes on working.

**When the game stumbles.** Some natives crash when they get something they do not expect. VINCØ catches that: your call then answers 0, false or `nil`, and the log says which native it was and where you called it. A native that crashes
three times in a row is not called any more until the game starts anew. So an odd 0 is a reason to look into the log. Not everything can be caught; save before you try unknown natives.

**People on command.** VINCØ helps with four orders, because the game alone does them by halves: `TASK_HANDS_UP` (the hands stay up for as long as you said), `TASK_FLEE_PED` and `TASK_FLEE_COORD` (they run instead of walking), and
`TASK_ENTER_VEHICLE` (whoever stands still for 3.5 seconds walks up to the vehicle, and whoever stands beside it is put onto the seat, as long as the seat is free and the vehicle stands). Another order to the same person ends the help. It never touches the player.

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
| `vh.api()` -> text | the [version of the interface](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#versions-of-the-interface), `"1.1"` |
| `vh.allowed(group)` -> bool | may this mod use the functions of this [group](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#permissions)? Changes when the player changes their mind |
| `vh.has(path)` -> bool | is there such a function? `vh.has("draw_icon")`, `vh.has("store.keys")`. True also when your manifest does not name its permission |
| `vh.log(...)` | one line in the log, any values. The last 20 stand beside the mod on the page *Lua scripts* |
| `vh.notify(text)` | a short message on the screen |
| `vh.translate(text) -> string` | the text in the language of the menu when it knows it, else the same text |
| `vh.version()` -> text | always `"0.12.0"`, the first interface, which old mods ask for. It does not grow: use `vh.api`, or `vh.has` for one function |

**When your mod is called**

| Function | |
|---|---|
| `vh.on_frame(fn)` | every tick, for as long as the mod runs |
| `vh.on_stop(fn)` | runs when the mod ends: switched off, loaded again, or stopped by an error. `fn(why)` hears which one it is (in testing): `"off"`, `"reload"`, `"load"`, `"undo"`, `"fresh"`, `"needs"`, `"error"`. See [Giving back](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#giving-back) |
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
| `vh.clock()` -> ms, count, ms | a fine clock for measuring, how many natives this mod has called so far, and how long the menu has waited for the game inside of calls (a vehicle being made) |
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
| `vh.release(entity)` -> true; or false, why | spawn or natives | you are done with something you made: the menu deletes it when nobody looks. Better than `vh.delete` for everything the player sees. Somebody you adopted (`vh.adopt`) is the game's own again instead, and never deleted. A no says why: `"not yours"`, `"gone"` |
| `vh.take_back(entity)` -> true; or false, why | spawn | something **this mod** released and that still waits is yours again: `vh.delete` and `vh.release` take it once more (in testing: not seen in the game). A no says why: `"not yours"`, `"gone"` |
| `vh.adopt(entity)` -> true; or false, why | natives | somebody or something of the street is yours for a while: the game does not tidy it away (in testing: not seen in the game). Never you, anybody of the story or held by a mission, or what another mod holds; at most 64 at a time. `vh.release` gives it back to the game, and the menu does when your mod ends, however it ends. It answers at once. A no says why: `"gone"`, `"you"`, `"story"`, `"mission"`, `"taken"`, `"full"`, `"refused"`. `vh.native("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", entity, true, true)` on something you did not make goes the same way, without an answer |
| `vh.ask_object(model, vector)` -> ticket; or nil, why | spawn | asks for a thing without holding the game up. A no says why: `"off"` (experimental spawning), `"full"`, `"busy"` (eight of yours are on their way) or `"no"` (in testing) |
| `vh.asked_object(ticket)` -> entity; or nil, why | spawn | what came of it: `"waiting"` until the game has the model, then once the thing or `"no"`. It is yours like one of `vh.spawn_object`. Look again every picture with `vh.wait(1)`. When your mod ends first, the thing goes as soon as it comes (in testing) |
| `vh.spawn_object(model, vector, [heading])` -> entity or nil | spawn | makes a thing; its heading is not used |
| `vh.spawn_ped(model, vector, [heading])` -> entity or nil | spawn | makes a person or an animal |
| `vh.spawn_vehicle(model, vector, [heading])` -> entity or nil | spawn | makes a vehicle. `model` is the key from `vh.find_model` or `vh.model_key`, the heading in radians. `nil` when *SETTINGS › Labs › experimental spawning* is off or the game made none. The game may stand for a moment until the model is there What your mod made stays its own until it deletes or releases it, and the menu lets go of the rest when the mod ends. A mod can have 1,024 such things in the world at once: with all of them still there the answer is `nil, "full"`, and the log says so once (in testing) |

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
| `vh.go_limp(ped, ms, [most], [kind])` -> true; or false, why | natives | in testing: the game lets go of somebody's body for `ms` to `most` milliseconds (1 to 20,000), then they get up by themselves. `kind`: `relax` (left out: they sink down), `script` (they fight for balance) or `plain`. Never anybody of the story or of a mission, a guard, an animal, the dead or somebody in a vehicle; the player's own figure may be let go of on foot. A no says why in a word, as `vh.throw` does |
| `vh.anim_play(ped, dictionary, clip, [ms], [flags], [blend])` -> true; or false, why | natives | in testing: somebody plays one clip of the game, by the names of its dictionary and its own. The dictionary has to be loaded (`"not loaded"`). `ms`: how long, -1 when left out; `flags`: 1 (left out) again and again, 0 once; `blend`: how many seconds it fades in and out, 0.25 when left out. For the same people as `vh.go_limp` |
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
| `page:no_profile()` | keeps the switch, choice or slider you added last out of the player's [profiles](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#profiles), for one that starts something now |
| `page:set(row, value)` | what a switch, a choice or a slider shows; its function is not called |
| `page:title(text)` | another title |
| `page:clear()` | takes all rows away, also from inside the function of one of them |
| `page:open()` | shows this page |
| `vh.open_page([title])` -> bool | opens the menu on the page of **your mod** with this title, without one on the first; false when the menu cannot open now. A title none of your pages has is an error |
| `vh.open_wardrobe()` -> bool | opens the wardrobe of the menu: the player changes clothes where they stand, with their own clothes and the whole catalogue. False when the menu cannot open now |
| `vh.back()` | one page back |
| `vh.ask_text(title, [start], fn)` | the player types a line; `fn(text)` after Enter. After Esc nothing is called. One question at a time for all mods. While the apps on the phone are open it is written there |

**Settings in one go**, the older way: new mods better use [`vh.settings`](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#settings). The usual page of settings needs no function for each row. The values are kept in the store as `cfg.<id>`:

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

### Settings

| Function | |
|---|---|
| `vh.settings{settings, [title], [rows], [changed]}` -> table, page | a page of settings, drawn by the menu and kept for you. The table always has what the player chose |
| `vh.bundle{parts, [title], [top], [changed]}` -> table | a mod in [parts](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#bundles-one-mod-in-parts), each with its own switch |

```lua
local cfg = vh.settings{title = "Ferry",
  {label = "Work"},                                                                      -- a heading
  {id = "pay", label = "Pay for a trip", min = 50, max = 500, step = 50, default = 200, unit = "$"},
  {id = "who", label = "Who calls", options = {{"any", "Everybody"}, {"friends", "Only friends"}}},
  {id = "ring", label = "Ring", default = true, help = "A tone with each call."},
  {id = "tone", label = "Which tone", options = {"short", "long"}, when = "ring"},       -- only while Ring is on
  {id = "boat", label = "Name of the boat", type = "text", default = "Marlin"},
  {id = "colour", label = "Colour of the arrow", type = "colour", default = "#4FD1B5"},
  {id = "horn", label = "Sound the horn", type = "key", press = function() vh.notify("Toot") end},
  changed = function(id, value) vh.log(id, value) end,                                   -- may be left out
}

if cfg.who == "friends" then vh.log("only friends call") end
cfg.pay = 300                        -- changes it and the row; changed is not called
```

**In the table itself `cfg` is not there yet:** Lua makes the name `cfg` only when `vh.settings` is through. The functions get it handed over, `changed(id, value, cfg)` and `rows(page, cfg)`; for `press` write `local cfg` in a line of its own first.

| `type` | Its value | Fields of its own |
|---|---|---|
| `switch` (when left out) | true or false | |
| `number` (when there is a `min`) | a number | `min`, `max`, `step`, `unit`; at most 201 steps |
| `choice` (when there are `options`) | the option, not its number | `options`: texts, or `{value, text}`. So the text may change later, and the choice stays |
| `text` | a text | `most`: its longest, in bytes, 60 when left out |
| `key` | the number of the key, 0 for none | `press`: what it does while the menu is closed. `default` is the [name](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#keys-and-the-menus-own-rows) of a key |
| `colour` | a number for `vh.draw_*`, `0xRRGGBBAA` | `default` as `"#RRGGBB"` |
| `section` (without an `id`) | | a heading |

`rows = function(page, cfg) ... end` puts rows of your own under the settings, each time the page is drawn: what you add to the page in another way goes when a `when` changes. `help` is the text beside a row. `when` shows a row only while another setting has a value: `"ring"` (it is on), `{"who", "friends"}`, or a function of the table. The last row, *Back to the defaults*, comes by itself; it leaves the keys.

**What is kept** stands in `settings.json` in the folder of the mod, apart from the store, so a save state never turns a setting back. Only what differs from the default is written: when you change a default, everybody who left it alone gets the new one.
Labels and helps are put into the player's language when the language file of the mod or of the menu knows them.

### Profiles

A profile is what the player saved under *MODS › Library › Profiles*: which mods and parts are on, their settings and, if the player wants that, the [order of loading](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-order-of-loading). It is used in one step, without a restart, and one step brings everything back. What takes part: everything in `vh.settings` but the
keys, the switches of a bundle, and switches, choices and sliders you made with `page:toggle` and the like, found again by the title of the page and their label. Your store is never part of it. When a profile is used, your `changed` and the functions of the rows are called as if the
player had done it, so do not start anything there that takes the player by surprise, or put `page:no_profile()` behind that row.

### Bundles: one mod in parts

A big mod is easier to live with in parts that the player switches one by one. Each part is a mod of its own in `parts\<id>\main.lua`; the `main.lua` of the bundle only lists them:

```lua
vh.bundle{title = "Harbour",
  {area = "Work"},
  {id = "ferry", name = "Ferry", on = true, about = "Take people across."},
  {id = "fishing", name = "Fishing", about = "Catch something and sell it."},
}
```

- The page of the bundle has a switch for each part, on from the start with `on = true`, and the library shows them as parts. The choice is kept.
- A part has everything `vh` offers. Its pages, timers, events, keys and markers go when it is switched off, and its `vh.on_stop` runs. `vh.part` says which one it is: `{id, bundle, running, switch}`.
- An error in one part does not stop the others. After three in a minute the part is stopped, and the log says so as `<id>: error: ...`.
- All parts share one store and one set of permissions, those of the bundle. Settings are apart: `vh.settings` in a part cannot get into the way of another part's.
- Keys and meters are apart as well (in testing): when two parts take the same key with `vh.hotkey`, one press calls both, and a part that gives the key up or is switched off leaves it to the other. Two parts may call a meter the same; each has its own bar.
- `top = function(page) ... end` puts rows above the switches, `changed = function(id, on) ... end` hears about every switch. The answer has `running(id)`, `switch(id, on)` and `page`.

### Keys and the menu's own rows

| Function | Permission | |
|---|---|---|
| `vh.hotkey(key, fn)` | | `fn()` when the key with this name is pressed while the menu is closed; `nil` in place of the function takes it off. Better use `page:key`, so that the player can change it |
| `vh.key_down(key)` -> bool | | is it held down right now? The name, or the number `vh.key_code` gave |
| `vh.key_code(key)` -> number or nil | | the Windows number of the key with this name, `nil` when there is none of this name |
| `vh.row(tab, row, [value])` -> true, state; or nil, why | menu | uses a row of the menu by the names on the screen: `vh.row("Wanted", "Never wanted", true)`. Without a value a switch flips, a button runs, a choice moves on. Risky rows and those with a question are refused. A mod you switch on or off this way starts or stops when the call into your mod is over |
| `vh.row_state(tab, row)` -> true, state; or nil, why | | reads such a row |
| `vh.widget_look(name, [look])` -> look or nil | menu | how a widget looks, `"all"` for all of them: `{size = 60 to 160, opacity = 20 to 100, design = 1 to 8}` (7 is Slate; weather, speedometer, status, wanted, weapon, compass and minimap do not have it and stay as they are; 8 is Modern, the look of new players). What you leave out stays |
| `vh.shown(value, [tell])` -> true, place; false; or nil | | has the menu a display for this value? Then leave yours away, so that nothing stands on the screen twice. `place` is where it stands: `{x, y, w, h}`, so that yours can go beside it. `nil`: a value the menu does not know. See below |

**Values of `vh.shown`**: `speed`, `fuel`, `belt`, `speed_limit`, `money`, `stars`, `ammunition`, `weather`, `time`, `street`, `turn` (the next one of the route), `health`, `stamina`, `values` (the bars of `vh.meter`). What the police know: `known_face`, `known_clothes`, `known_car`, `known_camera`, and `fits_face`, `fits_clothes`, `fits_car` for what an officer would see on the player right now (all since 1.1). It says whether the player has such
a display switched on, also while it rests or all widgets are hidden: whoever hid them does not want yours in their place. Ask anew each time you draw: `if not (vh.has("shown") and vh.shown("turn")) then ... end`.
`tell` says something the menu does not know by itself, and it holds for two seconds: `vh.shown("belt", true)` the belt is not fastened (the light in the speedometer), `vh.shown("money", true)` the wallet and the bank are wanted now,
`vh.shown("known_face", true)` the police know the face: while a mod says one of the four `known_` values once a second, true or false, the Wanted widget has a row of four symbols, also without a star,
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
| `vh.save_state()` -> table; or nil | | which save of the game the stores belong to now, see below. `nil`: it is not clear yet |
| `vh.read_file(path)` -> text; or nil, why | files | a file in the mod's folder, also `"data/list.txt"`, up to three folders deep. `nil` when it is not there or larger than 4 MiB; `nil` and the reason when another program holds it: then do not write over it |
| `vh.write_file(name, text)` | files | writes a file directly into the mod's folder, never into a folder in it: whole or not at all, at most 4 MiB. When it cannot be written, that is an error. So is a new file when 256 files lie in the folder already, and a text while 16 MiB of the mod still wait for the disk |
| `vh.json.encode(value)` -> text | | a value as JSON |
| `vh.json.decode(text)` -> value; or nil, why | | and back |

**Names of files** and of each folder on the way are up to 64 characters long: English letters, digits, `-` and `_`, with single dots inside. A blank, an umlaut, a `\`, two dots in a row or a dot at either end is an **error**, not a `nil`: `"my list.txt"` and
`"data/größe.txt"` stop the mod. So do names that Windows keeps for itself, such as `con` or `nul`.

`vh.write_file` writes text and data. It is an **error** to write a file that Windows runs or loads when somebody opens it, or acts on when the folder is only shown: a name that ends in `.exe`, `.com`, `.scr`,
`.bat`, `.cmd`, `.ps1`, `.vbs`, `.js`, `.hta`, `.msi`, `.jar`, `.py`, `.reg`, `.lnk`, `.url`, `.scf`, `.dll`, `.asi` and the like (the whole list: `kNeverWritten` in `menu/mod_grants.h`), a `desktop.ini`, and the
mod's own `manifest.ini`. The last ending decides, in any capitals: `"notes.exe.txt"` is written. Every other name is written as before, among them `.txt`, `.json`, `.csv`, `.ini` and `.lua`.

The store is a file of its own for each mod and is written about once a second.

**The store follows the save.** Whenever the game saves, the menu keeps the stores of all mods as they are at that moment. When the player loads that save later, the same stores come back: a mod whose store is another one then is ended
(`vh.on_stop`) and started again with it. When it is not certain which state belongs to the loaded save, the player is asked once. Your mod need not do anything for this. Two things to know:

- What is a **setting** never goes back: the keys `cfg`, `cfg.…`, `key.…`, `on.…` and `….cfg`, `….cfg.…`. Keep the player's choices under such a key, and what happened in the game under any other.
- Only the store goes back. Other files of your mod stay as they are, and so does what your mod did to the game.

After each load, and once at the start, every mod gets the event `save_loaded`; `vh.save_state()` gives the same table at any time. Its fields: `matched` (the stores are those of this save), `older` (the game's clock stands earlier than before the load),
`asked` (the player was asked), `day` (of the game, counted as `stage.lua` counts), `from` (`"autosave"`, `"save 3"` or `"unknown"`), and `on` in `vh.save_state()` (the player can switch this off: SETTINGS > System > *Mods follow your saves*). `start` says what the player chose under
SETTINGS > System > *Where you start after loading*: `"saved"` (the menu takes them to the place of the save by itself, a few seconds after the load; wait for `start_place` before you put something beside them), `"game"` or `"ask"`.
In testing: it has been proven with test programs, not yet in the game.

A mod that sells something can also have the player asked after a load that nobody knows, "undo it or pay for it": copy `receipts.lua` from *Pet* into your folder (with `stage.lua`); its head says how. It stays quiet when the menu has settled the load.

**Save protection.** With SETTINGS > System > *Save protection* the player decides whether something may be changed that stays in the save. `vh.cash_take`, `vh.bank_take`, `vh.give_item` and the others then give `false` and the reason: show it to the player.
Money your mod pays in while the question is open is booked after the "yes". `vh.native` gives `nil` and the reason for a native that changes the save, such as the one that uncovers the map.

JSON holds tables that are either a list or have texts as keys,
not both, and no functions or entities.

### Notes, jobs and questions

These are the panels of VINCØ. The player moves and sizes them, and they stay out of the way in scenes of the game.

**How much stands on the screen.** Two notes at a time for all mods together (three with *Amount of messages* on Everything); a warning (`alarm`, `error`) and the answer to a key (`receipt`) go first, other notes wait their turn and are not shown during a fight, a chase, a mission or a question. News of your mod with the same `title` take each other's place, the same words within two minutes count as background, and a note that waited too long (20 s, 90 s after a fight) does not come up late. Up to four lines of the text are shown. Nothing is lost: every note is in *Past notes* on the phone, and a note with a sum of money (`$`) is always shown. So put the subject into `title` (or write `Subject: text` with `vh.notify`), keep the text short, and say what matters first.

| Function | |
|---|---|
| `vh.note(text)`, `vh.note{kind, title, text, amount, seconds}` -> bool | a note in the corner. `kind`: `info`, `alarm`, `error` or `receipt`; `amount` stands on the right (`"$150"`); `seconds` 0 or left out: by the length of the text; more than 10 (a warning: 12) counts as that. `background = true` in the table: nothing the player has to see now, so with *Amount of messages* on Normal or Little it is only kept in the list of past notes |
| `vh.task_line(id, {left, mid, right, progress, warn})` | a line at the top of the screen for a job that runs. `progress` 0 to 1 draws a bar, `warn` turns the middle amber. **Tell it again at least twice a second** (from `vh.every(500, ...)` or each frame): a second after the last time it goes by itself, so a 1000 ms timer makes it blink. `vh.task_line(id)` takes it away |
| `vh.prompt{text, price, at, entity, radius, on_use}` -> id or nil | one key for something in the world: shown while the player is within `radius` metres (2.5) of the place `at` or of the entity. `on_use()` each time; the prompt stays until `vh.note_close` |
| `vh.talk{text, name, side, level, options, ped, seconds, game, on_answer}` -> id or nil | somebody asks, up to nine answers. The panel stands beside `ped`; `level` 1 to 5 shows how they feel about you. `game = true` (in testing): below your answers stand the game's own two, for a talk with anybody of the street; never beside somebody a mod made or took over |
| `vh.call{text, name, yes, no, ped, seconds, on_answer}` -> id or nil | yes or no while the game goes on. The answers are `"yes"` and `"no"`; without `seconds` it waits for 20 s |
| `vh.decide{title, text, facts, note, options, confirm, cancel, seconds, on_answer}` -> id or nil | choose, then confirm. Up to six options; without any it is a yes or nothing. `facts = {{"Price", "$420"}, ...}`: up to six lines of a name and a value between the text and the choice |
| `vh.note_close(id)` | takes a prompt or question of yours away. Its function is not called |
| `vh.note_keys()` -> yes, no, use | the keys the player has for them right now, as texts |

An **option** is a text, or `{id = "pay", text = "Pay the fine", right = "$120", why = "Not enough money", danger = true}`: with `why` it is grey and says so, `danger` makes it red. Without `id` it is its number, as a text.

`on_answer(id, why)` is called exactly once. Without an answer `id` is `nil` and `why` one of `closed`, `timeout`, `gone` (the person left), `scene` (a scene of the game began), `unseen` (it waited behind others and never came up) `read` (a talk
without options was read) or `game`: a script of the game wants something of that person just now, or the player chose one of the game's two answers. The menu has let go of them: give them nothing more to do. So nothing but the right `id` is a yes. When the function gives `nil` instead of a number, the panel cannot come now and `on_answer` is never called.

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
| `vh.hud.hint(body, [title], [seconds])` -> id or nil | a hint with a headline: a note of the menu, or the game's own hint box when the player has chosen that (ME > View > *Hints of VINCO and its mods*). This one and the next two take texts of 1 to 255 bytes and up to 60 s; more is an error |
| `vh.hud.tip(text, [seconds])` -> id or nil | a tip, shown the same way |
| `vh.hud.toast(text, [seconds])` -> id or nil | a short message, shown the same way |
| `vh.hud.clear(id)` | takes a hint down early |
| `vh.meter(id, label, value, [icon])` -> bool | a bar in the widget *Mod meters*. `id` and `label` have 1 to 23 bytes, `value` is 0 to 1; anything else **is an error, it is not cut**. The icon: `none`, `food`, `drink` or `sleep`. Six bars for all mods together; false when there is no room. `vh.meter(id)` takes it away |
| `vh.dim(alpha, [ms], [caption])` | darkens the game, 0 to 1, within `ms`, with a caption of up to 120 bytes. It lifts by itself 30 s after the last call and when the mod ends |
| `vh.guide([steps], [title])` -> bool | plays texts one after the other on a card; without steps those of `guide.txt` |

### Guides

`guide.txt` explains your mod inside the game. One step a line, at most 40 (the mods that come with the menu keep to 8: a card nobody reads to its end helps nobody); `title: ...` gives the title, lines with `#` are notes. The player goes on with NUM . and can play it again from the library.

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
| `vh.phone_call{name, icon, text, options, seconds, on_answer}` -> id or nil | somebody rings on the glass of the open phone: one to four `options` as in `vh.talk`, and a button to hang up. `on_answer(id, why)`, without an id when it was hung up (`"closed"`) or nobody answered (`"timeout"`). nil while the phone is away: then ask with `vh.call` or `vh.decide`. `vh.note_close(id)` ends it |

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

An item is a text or a table. `kind`: `row` (when left out), `head`, `section`, `text`, `button`, `step`, `bar`, `chart`, `card`, `photo`, `input`, `switch`, `choice`, `notice`.

| Field | |
|---|---|
| `text`, `sub`, `right` | the words, 70, 90 and 40 bytes, 600 for the kind `text` |
| `tone` | `good`, `warn`, `bad` or `quiet` |
| `open` | choosing it goes to this path |
| `on` | a function, called with 0, or with -1 and 1 for a `step` |
| `confirm`, `danger`, `why` | a question first; red; grey with this reason |
| `value` | 0 to 1 for a `bar` |
| `value`, `number`, `max` | of an `input`: what is written there now, whether it takes digits only, and how many characters at most (1 to 60, 40 when left out). `sub` stands in the empty field |
| `half` | a `row` or a `button` that shares its line with the next `half`: two buttons, or two tiles with `right` as the large value. Two short buttons that stand alone after one another become halves by themselves |
| `is` | of a `switch`: whether it is on |
| `fields`, `chosen` | of a `choice`: up to eight `{"Boats", "12"}`, a name and, if you like, a number; `chosen` is the one that is lit, from 1. `on(n)` gets the new one |
| `top` | on one `button`: it stands in the line of the title |
| `search` | on an `input`: a field to search with |
| `paper` | on a `card`: drawn as a paper of the state, with *LEONIDA* on it and `right` as its stamp |
| `points` | up to 60 numbers for a `chart` |
| `fields` | up to eight pairs for a `card`: `{{"Number", "L3F2"}, {"Valid", "yes"}}` |
| `picture` | for a `row`, `step`, `card` or `photo`: the key or the name of a model, the name of a weapon, or the number of a weapon, a piece of clothing or any other good, as on a [screen](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#screens). Without one in the menu's libraries the sign of your app stands in its place |
| `face` | on a `card`: a place for a face at its left, for a licence or an identity card. `true`: a sign. `"lucia"` or `"jason"`: their picture when the player took one ([vh.face_picture](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-world)), marked as a placeholder, else the sign (1.1, in testing). It counts more than `picture` |

A `photo` is a picture over the whole width, with `text`, `right` and `sub` under it; with `on` or `open` it can be chosen. Beside a picture or a face a card has less room: the first field stands next to a picture, the first two next to a face, so put short ones there. Only pictures in view are loaded, and they go when the phone is put away. The kind `photo` is an error in 1.0; `picture` and `face` are left out there.

An `input` is a field the player writes in, on the phone itself. After Enter `on(text)` is called with what was written, `""` when they emptied it; after Esc nothing is called. Menu 1.0 does not know the kind and refuses the page, so ask first:

```lua
if vh.has("phone_call") then page[#page + 1] = {kind = "input", text = "Name of the boat", value = name, max = 24, on = rename}
else page[#page + 1] = {kind = "button", text = "Rename it", on = function() vh.ask_text("Name of the boat", name, rename) end} end
```

A `switch` is on or off, a `choice` offers up to eight words at once, a `notice` is a strip with a coloured edge for what the player has to know (`text` up to 200 bytes, `sub` below it, `tone`). They are new in interface 1.1 as the `input` is: ask `vh.has("phone_call")` first. A `row` with `on` whose `right` says `"on"` or `"off"` is drawn as a switch in the phone with tabs, also in older mods.

**Where your app stands.** The apps of VINCØ share fifteen tiles with tabs. An app of your own mod keeps a tile of its own behind them; more than sixteen tiles scroll. With *Phone size* on another choice every app has a tile of its own. You need not do anything for either.

**While the phone is open** it stays open. A question (`vh.talk`, `vh.call`, `vh.decide`) waits until the player puts the phone away, and its `seconds` begin when it is shown; after three minutes it is over (`"unseen"`). A `vh.call` without a `ped` rings on the glass at once. Set `urgent = true` for what cannot wait, such as an arrest or a fight: it is shown at once and closes the phone.
What your mod says with `vh.notify` or `vh.note` while the player is in one of your apps stands for four seconds at the top of the phone.

Icons: `dot`, `bank`, `chart`, `mail`, `card`, `call`, `globe`, `tax`, `car`, `heart`, `bag`, `home`, `shield`, `note`, `gear`, and the symbols of `vh.draw_icon` (`scissors`, `cup`, `pump` ...). At most 32 apps for a mod, 48 for all, 80 items on a page.

### Screens

A shop, a cash machine or a counter as a window of its own, with mouse, keyboard or pad: over the game's own while that one is open, or by itself where the game has none. New: not yet seen in the game.

| Function | |
|---|---|
| `vh.game_screens()` -> list of texts or nil | the full screens of the game that are open now, by name; `nil` while it cannot tell |
| `vh.screen{id, name, look, window, place, over, icon, colour, question, view, on_close, act, hidden}` -> text or nil | makes a screen and gives its key; nothing opens yet. The same `id` again takes the place of the old one. Nil when there is no room left |
| `vh.screen_open(key, [path])` -> bool, why | opens it on this page. When it is open already, it turns to that page; closed and opened in the same moment, it stays and `on_close` is not called. False with the reason in words when it may not |
| `vh.screen_close(key)` | closes it, as if the player had left it |
| `vh.screen_refresh(key)` | asks `view` again now instead of at the next second |

The names of the game's screens: `shop_menu`, `atm`, `map`, `pause_menu`, `settings_menu`, `help_menu`, `progress`, `rockstar_store`, `credits`, `hud_quick_select`, `laptop`, `arcade_game`, `photo_mode`, `cellphone`, `cellphone_camera`, `read_overlay`, `saveload_menu`. One without a known name is its number, such as `"0x04802F75"`. The event `game_screen` `{name, open}` tells when one opens or closes.

```lua
local basket = 0
local shop = vh.screen{id = "fruit", name = "Fruit stall", look = "shelf", over = "shop_menu", icon = "bag",
  view = function(path)
    return {title = "Fruit", right = "$" .. vh.cash(),
      groups = {{id = "fresh", text = "Fresh"}, {id = "juice", text = "Juice"}},
      {text = "Mango", price = 3, group = "fresh", count = basket, on_count = function(n) basket = n end},
      basket = basket > 0 and {lines = {{text = "Mango", count = basket, right = 3 * basket}}, total = 3 * basket,
        pay = function() if not vh.cash_take(3 * basket) then return false, "Not enough money" end basket = 0 end}}
  end,
  on_close = function(why) basket = 0 end}
vh.on("game_screen", function(_, v) if v.name == "shop_menu" and v.open then vh.screen_open(shop) end end)
```

**The looks.** `shelf`: groups at the left, goods as cards, a basket at the right. `case`: one thing large with a button to take it, its bars against what the player has. `mirror`: everything at the right side, so that the player's own figure stays in view. `machine`: a display and few large keys. `counter`: a person, what they say, what you want of them, papers. `hall`: a stage to draw on, with tabs above it, a strip at the left and a bar of buttons under it ([The stage of a hall](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-stage-of-a-hall)). Every field works in every look, and a `section` stands with the items after it. To see a page without the game: `screens_preview`, built with the tests ([tools/screens_preview.cpp](https://github.com/BattleOnTheRock/VINCO/blob/main/tools/screens_preview.cpp)).

**The page.** `view(path)` answers as for the [phone](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#apps-on-the-phone): a table with `title`, `sub`, and items, asked when a page opens and once a second. All kinds and fields of an item count here too, up to 200 items. An item can also have:

| Field | |
|---|---|
| `picture` | the key or the name of a model, the name of a weapon, or the number of a weapon, a piece of clothing or any other good (as in `vh.goods`): the picture of the menu's libraries. For food, drinks and small things that are no good of the game there are words like `"good_salad"`; `tools/goods_pictures.tsv` in the source lists them. `"@my-mod/name"`: your own `pictures/name.png` in the folder of your mod, 384 x 216 pixels; the name has letters, digits, `-` and `_` only, and a new picture needs a new name (1.1, in testing). Without one there the shop's icon stands in its place |
| `price`, `old_price` | a number becomes `$1,234`, a text stays as it is |
| `count`, `most`, `on_count` | how many, up to `most` (99); the function gets the new number |
| `on_move` | a function: the player can drag it with the left mouse button onto another one that has `on_move` too. It gets that one's place, counted from 1 among those that can be moved; your mod puts them in the new order. A click without dragging still chooses it (1.1, in testing) |
| `bars` | up to seven of `{name, value, was}`, 0 to 1; `was`: what the player has now |
| `tag` | a word on its corner, such as *New* |
| `lock` | why it cannot be bought; the player reads it |
| `group` | the `id` of the group it belongs to. Without one it is always there |

And the page:

| Field | |
|---|---|
| `right` | the words at the right of the head, such as what is in the wallet |
| `groups` | up to 24 texts or `{id, text, right, open, on}`: `open` goes to that page, else the group only sorts the items. `on` a function, or `true` for the one that is open now |
| `basket` | `{lines, total, pay, button, confirm, why}`; a line is a text or `{text, right, count, sub}`. `why` greys the button |
| `person` | `{name, says}` |
| `receipt` | `{title, text, lines, total, on}`: lies over the page until the player puts it away, then `on` is called |
| `empty` | `{text, sub, icon, tone, button, on, why}`: a sentence under a sign in the middle instead of the items and the basket, for *sold out*, *closed*, *you are not served here*. `tone` `"bad"` or `"warn"` colours the sign, `button` and `on` offer the one thing that helps. Your items may stay in the table: a menu before 1.1 does not know the field and shows them |
| `time` | `{left, all}` in seconds: a thin line that runs out. Your mod still ends the question itself |
| `paper` | `true`: a bill or a letter, dark on paper |

**The look `bag`.** The window of the inventory: things in places that the player moves with mouse, keyboard or controller. It takes no items; `view` gives the tables below instead, and what the player does there goes to `act(verb, v)`, a function in `vh.screen{}` that this look needs. The window moves nothing by itself: after each call it asks `view` again and shows what is there now. So your mod decides, and nothing is ever doubled by the window. Menu 1.0 knows neither the look nor `act`.

| Field of the page | |
|---|---|
| `title`, `sub`, `cash` | the head |
| `places` | up to eight of `{id, name, slots, largest, other, quick, wants, names}`. `largest`: `small`, `medium` or `long`. `quick = true`: the bar with the keys 1 to 6, `wants` what belongs into each and `names` what an empty one is called. `other = true`: it stands at the right, for what does not lie on the player |
| `things` | up to 400 of `{id, name, place = "pockets:3", n, stack, size, room, join}` and `type`, `about`, `note`, `note_tone`, `tab`, `group`, `rank`, `icon`, `picture`, `cond` (0 to 100), `hot` (stolen), `story` (cannot leave), `keep` (why it cannot be put down), `hand`, `busy`, `fits`, `amount`, `main` and `main_why` (the large button, and why it does not work now), `facts` `{name, value, tone}`, `stats` `{name, value, most, unit}`, `acts` `{id, text, why, danger}`. Two with the same `join` go onto one pile |
| `tabs`, `rows` | `{id, text, empty, empty_sub, wide}`: a section with the things whose `tab` is its `id`, as cards with their names, sorted under headings by the `group` and `rank` of a thing (without `group`: its `type`). `wide = true`: larger cards, for guns with their `amount`. The id `every` shows all things that way, the id `all` the places themselves, to put them in order. With `rows = true` it shows the list `rows` instead: `{id, tab, name, sub, right, about, icon, picture, tone, facts, acts}`, for keys and papers |
| `drop`, `drop_sub` | the question before something is put down, `{n}` in it is the number and the name. Without `drop` nothing can be |
| `locked`, `sort`, `note` | why nothing can be moved now; why it cannot be sorted; a line under the details |

| `verb` | `v` |
|---|---|
| `move` | `{id, to = "pack:4", n}` |
| `main`, `act` | `{id}`, `{id, act}` |
| `drop` | `{id, n}` |
| `sort` | `{}` |
| `row` | `{id, act, tab}` |

`act` answers with nothing, with a text the player reads, or with `false, "why"`. `hidden = true` lets this look stay open and be opened while the player is wanted, as long as no officer sees them; it closes at once when one does. It also closes when the game is not the window in front.

A page without a single item, or a group without one, says so by itself: *Nothing here right now*.

`on`, `on_count` and `pay` may answer `false, "why"`: the player reads the reason on the screen. A question belongs into `confirm`; `vh.decide` and `vh.talk` wait until the screen is closed. A notice shows only as the answer to what the player just did, everything else waits.

**A tool** that the player needs in the middle of things, such as a recorder, says `anytime = true` (1.1, in testing): it also opens and stays while they drive, fight or are wanted. The car and the enemies do not wait. Everything else below holds for it, too.

**What the menu does by itself.** It opens nothing in a mission, while the game asks something, in a scene, on the road, or when the player is wanted, fighting or being attacked, and closes at once when one of these begins, when they are hurt or draw a weapon. `on_close(why)` says `"closed"`, `"mission"`, `"danger"`, `"scene"`, `"off"` (its switch in *ME › View*) or `"gone"` (the game's own screen closed). It is not called when the mod itself ends. Whatever happens, the game has its keys again.

**The window.** How large it is belongs to the player (*ME › View › Shop windows*): a card at the right side, a strip along the bottom, or the whole picture. While they leave it as designed, `window` says what your screen is made for: `"card"` (the same as leaving it out), `"strip"` for a counter with few things to choose from, such as a bank, or `"full"`. `"full"` is always the whole picture, whatever the player chose: only for a screen that needs all of it, such as a game table. The page is the same in all of them; long texts go on in the next line, long lists scroll. The game stays visible through the card and the strip, so nothing on your page should rely on a dark ground.

`over` can be `shop_menu`, `atm` or one of the screens without a name. Then it only opens while that one is open, and leaving it leaves the game's as well: the menu presses the game's pause key for that. Whether every shop takes it is not proven yet; if not, the player closes the game's menu themselves. With `over` left out it opens at any place. Only the looks `case` and `mirror` stay while a camera of your own runs. At most 96 screens for a mod, one open at a time.

**A question as a window.** `question = true` is for a screen that comes up by itself and wants an answer. It never takes the place of the phone, of a panel that asks something, or of a screen of another mod or of another part of the same bundle: `vh.screen_open` is false then, and you ask with `vh.decide` or `vh.talk` instead. The built-in mods do that with one small file, [window.lua](https://github.com/BattleOnTheRock/VINCO/blob/main/mods-builtin/scripts/better-life/parts/home/window.lua): it takes what `vh.decide`, `vh.talk` and `vh.call` take, shows it as a window, and falls back to the panel.

[examples/shop-screen](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/shop-screen/README.md) is a small shop with all of it.

#### The stage of a hall

The look `hall` is for games and everything else that is better drawn than written: the groups are tabs above, `rail` is a strip at the left, and between them lies a stage of 1520 x 720. A hall always takes the whole picture, whatever `window` says, and the game shines through it as much as the player wants (*How solid shop windows are*): the stage has a dark ground of its own, so draw no ground over all of it, and put a patch behind words that lie on it. What you give in `scene` is drawn there; the menu moves it with every picture, although it asks `view` only once a second. A page without a `scene` is a list, as in the other looks. New: not yet seen in the game. A whole mod with it: *Casino night* ([draw.lua](https://github.com/BattleOnTheRock/VINCO/blob/main/mods-builtin/scripts/better-life/parts/casino/draw.lua), [views.lua](https://github.com/BattleOnTheRock/VINCO/blob/main/mods-builtin/scripts/better-life/parts/casino/views.lua)).

An item with `spot = {x, y, w, h}` lies on the stage and can be pressed there; `bare = true`: you have drawn it yourself, the menu only shows the frame when it is chosen. One with `rail = true` stands in the strip. Every other one is a button in the bar, `main = true` is the large one at the right.

| Field of the page | |
|---|---|
| `scene` | a list of things, up to 700, drawn from the first to the last. `clock` in it is a number: as long as it stays the same the time of the stage runs on, a new one begins at 0 |
| `rail` | `{title, sub, sign, lines}`; `lines` as in a basket: `{text, right, count}` |

A thing is `{"kind", x =, y =, ...}`. A `box`, `ring` and `reel` lie with their left top corner at `x`, `y`, everything else with its middle. Colours are `0xRRGGBB`.

| Kind | Its fields |
|---|---|
| `box`, `ring` | `w`, `h`, `r` (round corners), `colour`; box: `to`, the colour at its foot; ring: `thick` |
| `disc`, `glow` | `w`, `h`, `colour`; a glow fades out to its edge |
| `wedge` | `r`, `inner`, `a0`, `a1` in degrees from the top, clockwise |
| `line` | `x2`, `y2`, `thick` |
| `text` | `text`, `size`, `align` (`"centre"`, `"right"`), `w` and `h` to break lines in; `raw`: it is not translated |
| `card` | `w`, `rank` 1 to 13, `suit` 1 spades, 2 hearts, 3 diamonds, 4 clubs; `down`; `flip`: when it is turned over; `to`: its back |
| `chip` | `r`, `count` (how many lie on each other), `text` |
| `wheel` | `r`, `inner`, `size`, `parts` (`{text, colour}` for each field), `turn`, `ball` in degrees |
| `reel` | `w`, `h`, `count` (rows), `parts` (names of signs), `value` (which one stands in the middle, from 0); `from = {reel = }` where it began |
| `sign` | `name`, `r`: heart, diamonds, spade, club, seven, bar, cherry, bell, gem, star, coin, palm, sun, crown, trophy, gift, ticket, arrows, cards, wheel, reels |
| `dice` | `w`, `value` 1 to 6; while it moves it shows others |
| `person` | `r`, `colour` (clothes), `to` (skin), `seed` (hair) |
| `burst` | `r`, `count`, `ms`, `seed`: coins that fly |

| `image` | `w`, `h`, `name`: a picture, as in `picture` of an item. Until it is there: a plain box in `colour` |
| `shape` | `points` (`{x1, y1, x2, y2, ...}`, up to 8 corners counted from `x`, `y`, bent outwards everywhere), `colour` |

**A card instead of the hall.** With `deck = {w = 1180, h = 480}` in the scene the page is no hall but a card of glass that floats over the game. The menu draws its head (the name, the groups as slanted tabs, `right` of the page in a small field with a point before it, the way out) and its foot with the keys; the room between them, `w` (760 to 1600) by `h` (200 to 820), is yours, `x` and `y` counted from its left top corner. `tone` in `deck` is the colour of that point: `"good"`, `"warn"` or `"bad"`. The ground is always the dark one. Give every item a `spot`; one without stands at the lower edge.

**A slider on a stage.** An item with a `spot` and `on_slide = function(share)`: pressed or held with the left mouse button it hears where the pointer is along it, 0 at its left end and 1 at the right one, a little beyond when the pointer is. With `kind = "step"` and `on` as well the arrow keys move it.

How a thing moves: `from = {x, y, turn, scale, alpha, value}` is where it begins, `at` when, `ms` how long, `ease` is `"even"`, `"both"` or `"bounce"`. Before `at` it is not there; with `early = true` it waits at its beginning. `["until"]`: it goes then. `pulse`: it breathes, so many ms for one breath. A text with `value` and `from.value` counts up in dollars.

```lua
local clock, face = 1, 1
local hall = vh.screen{id = "dice", name = "One die", look = "hall", view = function()
  return {title = "One die", rail = {title = "One die", sign = "star", lines = {{text = "Last throw", right = face}}},
    scene = {clock = clock, {"box", x = 0, y = 0, w = 1520, h = 720, r = 22, colour = 0x0F5A44},
      {"dice", x = 760, y = 360, w = 160, value = face, colour = 0xFFFFFF, early = true, ms = 900, from = {x = 100, turn = -700}}},
    {text = "Throw", main = true, on = function() clock, face = clock + 1, math.random(6) end}}
end}
```

Know the result before you draw: the picture tells it, it does not decide it. To see any moment of it without the game: `mod_screens`, built with the tests ([tools/mod_screens.cpp](https://github.com/BattleOnTheRock/VINCO/blob/main/tools/mod_screens.cpp)).

### The world

| Function | Permission | |
|---|---|---|
| `vh.nearby_people([radius], [max])` -> list | | living people around the player, the nearest first: 60 m and 24 when left out, at most 120 m and 48. Never the player or the other main character |
| `vh.nearby_vehicles([radius], [max])` -> list | | the same for vehicles, 60 m and 16 when left out, at most 120 m and 32. In dense traffic it is not complete: the game names only the cars nearest to you, and a few further ones come from the people around. So cars can be missing in the middle of a long list, and a place without one in it need not be free: `examples/parking` trusts the first 16 |
| `vh.aimed_entity([within])` -> entity or nil | | what the player aims at, or did within that many ms |
| `vh.throw(entity, vx, vy, vz)` -> true; or false, why | natives | pushes it with this speed in m/s, at most 80. Never the player, their car, people in vehicles, anybody of the story or of a mission, or a car one of them sits in (the story: in testing). A no says why in a word: `"gone"`, `"yours"`, `"story"`, `"guard"`, `"seated"`, `"animal"`, `"dead"`, `"object"`, `"far"` (they only run away), `"busy"` |
| `vh.ray(from, to, [options])` -> table or nil | look | the first thing on the straight line between two places: `{x, y, z, nx, ny, nz, far, entity}`. `nx`, `ny`, `nz` say which way the surface looks, so `nz` near 1 is a floor; `far` is in metres from the start; `entity` is missing for houses and the ground. Options: `ignore`, one entity it passes through, and `what`: `"all"`, or `"world"`, `"things"` and `"vehicles"` with a `+` between. `nil`: nothing in the way, or that place is not loaded. It costs more than most calls: one or two a picture, and only while you need it (in testing) |
| `vh.model_size(key)` -> vector, vector; or nil | look | the lowest and the highest corner of a model, measured from its own middle: `high.z - low.z` is its height, and a thing stands on a floor when its middle is `-low.z` above it. `nil` for a model the game does not know. Ask once for each model and keep the answer (in testing) |
| `vh.water_at(vector)` -> height or nil | look | how high the water lies at this place, when the ground there is under it by more than 0.3 m. The height you give is about your own: the ground is looked for from 10 m over it to 60 m below. `nil`: no water, or only a puddle (in testing) |
| `vh.road_near(vector, [reach])` -> vector, heading; or nil | look | the nearest point of a road and its direction, **in degrees**. The game looks about 50 m far; with a reach in metres (200 at most) the menu looks round the point as well, for the middle of a big building. Leave it out when "no road here" is an answer you need |
| `vh.street(vector)` -> road, crossing, area, region | | names, `nil` for each one there is none of |
| `vh.gps_route([ahead], [step])` -> list or nil | | points of the route to the player's waypoint, every `step` metres (8) up to `ahead` (120, at most 500): `{x, y, z, h, d, turn, lx, ly, pitch, to, id, goal}`; `h` in degrees, `d` metres along the way, `turn` the number of the turn symbol. For drawing on the road: `lx`, `ly` the same place on the side of the road you drive on (`z` is the ground there), `pitch` how steep it is in degrees, `to` metres to the next turn after it, `id` a number that stays with a place while the goal is the same, `goal` true at the end of the route |
| `vh.doors_near(x, y, z, [radius])` -> list or nil | | real doors, the nearest first: `{id, x, y, z, far, open, locked, lockable, fixed}`; 45 m when left out, at most 100 |
| `vh.door_lock(id, locked, [any])` -> ok, message | natives | locks or opens a door you know from `vh.doors_near`. `any`: also one the game never opens by itself (`fixed`) or one without a lock. The answer says that the order was given |
| `vh.places_near(x, y, z, [radius])` -> list or nil | | the places of the game (shops, flats, motels, halls), the nearest first: `{id, x, y, z, far, shut, hidden, known}`; 60 m when left out, at most 300. `shut`: the story keeps this place closed, whatever lock its doors have |
| `vh.place_open(id, open)` -> ok, message | natives | opens or shuts a place you know from `vh.places_near`. The answer says that the order was given. The game may keep it in the save: give it back in `vh.on_stop` |
| `vh.hazard_lights(entity, [on])` -> ok, message | natives | the hazard lights of a vehicle, on when left out. The message is `light` (the car's own hazard light), `turns` (it has none, so left and right take turns) or `off`. They stay on when you get out, and go off with your mod; eight vehicles at most. Switch them off before you set an indicator |
| `vh.horn(entity, [how])` -> ok, message | natives | sounds the horn of a vehicle: `short` (when left out), `twice` or `long` (a second and a half). It ends by itself, also when the vehicle goes, the player gets out of it or your mod is switched off. A police siren is not touched |
| `vh.car_mine(entity, id)` -> ok, message | | this vehicle is the car `id` of your mod. When the player has *Pictures of your cars* on, the menu then takes a picture of it as the player walks away from it. `id`: 1 to 60 characters that stay the same for this one car |
| `vh.face_picture(who, [what])` -> text, why | natives | the picture of `"lucia"` or `"jason"` for the `face` of a card: `"there"`, `"none"` or `"busy"`, and why the last try gave none. `what`: `"take"` or `"delete"`. For `"take"` your mod sets the scene: a camera in front of the face, so near that the head fills half the height, soft light and a plain wall behind it. The menu puts itself and the phone away, waits up to 15 s until nothing lies over the head, copies that piece and looks at it: a ground that is not plain, a dark or a moved picture is thrown away and the old one stays. Take one only after the player pressed something. It stays on this PC, and no mod gets the picture (in testing) |
| `vh.car_picture(id)` -> text or nil | | what to put into `picture` of a page for that car: its own picture. `nil` while there is none |
| `vh.paint_colour(part)` -> number or nil | look | the colour behind the number of a paint, as `0xRRGGBB` (in testing). The number is the part in the place `paint1_colour` of a vehicle, also of one from the traffic. `nil`: no paint, or the game names no colour for it. Ask once for each number and keep the answer |
| `vh.mission()` -> bool or nil | | does a mission or an activity run? Leave the player alone then |
| `vh.units()` -> text | | `"imperial"` or `"metric"`, as the menu shows them |
| `vh.scene()` -> text, text; or nil | | the situation in one word, and how the player moves (see the event `scene`) |
| `vh.speedometer_cruise()` -> bool | | is the speedometer's own cruise control on? |

### People

| Function | Permission | |
|---|---|---|
| `vh.weapon(ped)` -> hash or nil | look | the weapon in the hand |
| `vh.hit_bone(ped)` -> hash or nil | | where somebody was hit last: the hash of the bone's name |
| `vh.wears(ped)` -> list or nil | look | the pieces of clothing |
| `vh.outfit(ped)` -> table or nil | look | what they add up to: `pieces`, `known`, `warm` (0 to about 1), `jacket`, `mask`, `uniform` (`police`, `tactical`, `military`, `fire`, `ranger`, `guard` or missing) |
| `vh.wear_uniform([job])` -> ok, message | natives | the player puts on a uniform, only the clothes: `police` (when left out), `tactical`, `military`, `fire`, `ranger` or `guard`. It takes a few seconds. No, when one is on already. A message that begins with `busy` means: ask again in a moment. Nothing of it gets into the save, and after a load the player wears their own clothes |
| `vh.wear_own()` -> ok, message | natives | takes that uniform off again. Never one the player chose in the menu. Do it in `vh.on_stop` as well. Should the answer there be `busy`, the menu takes the uniform off for you once your mod is off (in testing) |
| `vh.story_person(ped)` -> bool, who | | somebody of the story, a mission or an event: leave them alone. The game holds a mod's people the same way, so they count too; `who` is then `"mod"`. `"now"`: a script of the game holds them, or an event of the game wants something of them at this moment (in testing): if they were yours, let go without ending what they do |
| `vh.say(ped, line, [take])` -> bool, why | natives | a line of the game's own voice. `line`: a short name from `vh.lines`, a name of the game's, or its number. True means that the game took it; a voice that does not have the line says the nearest one in meaning, or nothing |
| `vh.speaking(ped)` -> bool, number, name | look | does somebody speak now, and which line |
| `vh.last_line(ped)` -> number, name; or nil | look | what they said last |
| `vh.hush(ped)` -> bool | natives | ends such a line, never one of the story |
| `vh.lines()` -> list | | all short names: `{say, name, number, heard}`; `heard`: somebody has heard it in this game |

### Money and things

All of it goes through the same checked bookings as the menu's own money rows. Each answers `ok, message`.

| Function | Permission | |
|---|---|---|
| `vh.cash()` -> dollars or nil | | the wallet |
| `vh.bank()` -> dollars or nil | | the account |
| `vh.cash_add(amount, [why])`, `vh.cash_take(amount, [why])` | cash | 1 to 5,000 in, 1 to 20,000 out. `why`: what it is for, in a few words, for the account book below. What no longer fits into the wallet ($20,000) goes into the account, as a second entry in the account book; `vh.cash_add` refuses when the wallet is full already. When the account does not take the rest, nothing is booked and the answer is `false` with the reason: what the wallet had taken is taken out again (in testing) |
| `vh.bank_add(amount, [why])`, `vh.bank_take(amount, [why])` | cash | 1 to 2,000,000, booked a moment later |
| `vh.ledger([{since, to, from, pot, who, max}])` -> list, sums | cash | what all mods have booked, the newest first, and the sums of it ([the account book](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#the-account-book)) |
| `vh.ledger_note(pot, sum, [why])` -> id | cash | a note in the account book in the pot `"tied"` or `"unexplained"`. No money moves |
| `vh.give_item(hash, [count])`, `vh.take_item(hash, [count])` | bag | 1 to 10 things into the bag or out of it |

```lua
local paid, why = vh.cash_take(50)
if not paid then return vh.notify("Not paid: " .. why) end
```

#### The account book

In testing. The menu writes down every booking a mod makes with these four functions, whether the mod knows of it or not. Say what it is for: `vh.cash_take(50, "Bus ticket")`. A table with the field `why` does the same. `vh.ledger()` gives the entries, the newest first:
`{id, day, minute, mod, pot, sum, why, who}`. `sum` is above 0 when money came in. `day` counts as `stage.lua` counts, `minute` is that of the day; both are `nil` when the clock could not be read. `mod` is the folder of the mod, or the `id` of the part of a bundle. `who` is `jason` or `lucia`.

| Field of the question | |
|---|---|
| `since`, `to` | from this day on, up to the end of that day. `since` may be a fraction: 5.5 is noon of day 5 |
| `from` | only this mod or part |
| `pot` | `cash`, `bank`, `tied` or `unexplained` |
| `who` | `jason` or `lucia`: each has a wallet and an account |
| `max` | how many entries at most, 50 if you do not say, 2,000 at most. 0 gives the sums alone |

The second answer holds the sums of **all** that fit, not only of those in the list: `{cash, bank, tied, unexplained, count, waits}`. `waits` is how many of them are still on their way.

- The book belongs to the save. After a load it is the one of that save, as with the store.
- It keeps 2,000 entries. What is older goes into the sums, as long as you ask neither for a time nor for a mod.
- A booking may wait for its turn: its entry has `waits = true` until then. What did not come after all, because the wallet was full or the game refused, gets an entry of its own with the reason `did not go through`. So the sums agree with the money.
- What you find and spend in the game itself is not in it. The game tells nobody about that.
- `tied` is money that is still yours but lies elsewhere, such as bail: note it with `vh.ledger_note("tied", 500, "Bail")`, and with a minus when it is back or lost. `unexplained` is a mark on money, no second currency. The part *Economy & money* keeps it.

### Goods and weather

| Function | |
|---|---|
| `vh.carried()` -> list; or nil, why | what the player has on them, by the game's own count: `{hash, name, n, group, kind, about, weapon}`. `group` as in `vh.goods`. Of a gun `weapon` is `{class, calibre, mode, word, size, rounds, magazine, hand}`: `size` the magazine, `rounds` all it has, `magazine` what is in it now, `hand` whether it is in their hand. Money, clothes and parts of guns are not in it |
| `vh.goods(group)` -> list; or nil, why | the game's own goods of one group: `{hash, name, kind}`. `name` is in the language of the game; `kind` is the heading a card, a film or an animal stands under, often empty |
| `vh.weather()` -> table or nil | the weather one sees: `{hash, name, next, next_name, part}`. The game blends from one kind to another and can stay at the end of that for long, so its own "previous weather" is often the old one. `next`, `next_name` and `part` (0 to 0.5, how far it is) are only there while another weather is coming. nil while it cannot be read |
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
| `vh.marker_add(vector, [style])` -> id or nil | styles: `waypoint` (when left out), `friendly`, `objective`, `safehouse`, `own` for a place the player marked (it looks like `objective`, and the nearest of them wait at the edge of the menu's own minimap), or the hash of one |
| `vh.marker_add_for(entity, [style])` -> id or nil | follows somebody or something, and stays where it was when they are gone |
| `vh.marker_remove(id)` -> bool | takes it off the map; false when it is not one of yours |

**Changing one of yours**

| Function | |
|---|---|
| `vh.marker_colour(id, colour)` -> bool | `red`, `green`, `light_blue`, `yellow`, `gold`, `orange`, `purple`, `pink`, `white`, `grey`, or the hash of a blip modifier; `nil` for the colour of the style. `false`: the colour is not on the marker |
| `vh.marker_move(id, vector)` -> bool | puts it elsewhere; it follows nobody any more |
| `vh.marker_name(id, name)` -> bool | its name: a key of the game's own text table, or the hash of one. Free text is not possible |
| `vh.marker_scale(id, size)` -> bool | above 0, at most 10 |
| `vh.marker_sprite(id, icon)` -> bool | its symbol, by the game's name, for example `"BLIP_EMOJI_FIRE"`, or the hash of one |

Only markers of your own mod can be changed. They go when the mod ends.

**Places with names on the map of the pause menu** (in testing, 1.1). The game's markers cannot carry a name of yours, and it shows only some dozens of them. These are drawn by the menu itself, thousands if you like:

| Function | |
|---|---|
| `vh.map_places(key, list)` -> bool | your places, a list for each `key`; a new list takes the place of the old one, `nil` or `{}` takes it away. Each entry: `{name, x, y, icon, colour, group, note, inside}` |

`name`, `x` and `y` are needed. `icon`: a symbol as for `vh.draw_icon` (`pin` when left out). `colour`: a word as for `vh.marker_colour` (`light_blue`). `group`: what it is, for the legend and the card ("Cafes"); places with the same word are one row there. `note`: a short line on the card. `inside = true`: you can walk in; such a place has a mint ring and a small door. `group` and `note` are translated, `name` is not. `false`: more than 12,000 of all mods together, or a version of the game whose map cannot be drawn on. The player switches it with *Places on the world map*. More: [map-places.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/map-places.md).

### Drawing

Everything drawn stands for one picture, so call these in `vh.on_frame`. Places are 0 to 1 from the top left corner, sizes are parts of the screen's height.

| Function | |
|---|---|
| `vh.world_to_screen(x, y, z)` -> sx, sy; or nil | where a place of the world is on the screen; `nil` behind you |
| `vh.draw_over([x, y, z])` -> bool | what this mod draws from here until the picture is done hangs over that place of the world: rectangles, texts, symbols and darts move with it sixty times a second, however fast the camera turns. Draw them where `vh.world_to_screen` says that place is. Without a place: from here on no longer. False: it is not on the screen |
| `vh.draw_as(kind)` | what this mod draws from here until the picture is done: `"display"`, `"marker"`, `"guide"`, `"threat"`, `"effect"` or `"warning"` |
| `vh.draw_rect(x, y, w, h, rgba)` | a box, from its top left corner |
| `vh.draw_text(text, x, y, size, rgba, [align])` | `align` 0 left, 1 middle, 2 right; 120 bytes |
| `vh.draw_icon(name, x, y, size, rgba, [plate])` -> bool | a symbol around this point, on a round plate if you give its colour; false for a name there is none of |
| `vh.draw_mark(x, y, size, angle, rgba)` | a slim dart, turned clockwise from straight up, in degrees |
| `vh.draw_arrow(x, y, size, angle, [opacity])` | the arrow of the navigation, the same way |
| `vh.draw_arrow3d(x, y, z, heading, [options])` | a solid arrow lying in the world, `heading` in degrees. Options: `size`, `opacity`, `height`, `pitch` (degrees), `lead` (0 to 2 frames), `color` (`mint`, `blue`, `amber`, `pink`, `white`), `style` (`"chevron"`, `"arrow"` or `"goal"`, a ring with a pin above it), `turn` (true, or 0 to 1 for how much it glows), `hover`, `light`. At most 40 a frame |

**Light that stays.** A light drawn with `vh.native("GRAPHICS::DRAW_LIGHT_WITH_RANGE", ...)` lasts one picture of the game, and a mod misses about one picture in seven: it flickers. These are drawn by the game in every one of its pictures.

| Function | Permission | |
|---|---|---|
| `vh.hold_lights(list, [ms])` -> bool, frames, missed | natives | your lights for the next `ms` (1 to 1,000, 500 when left out); give them again before that time is over. The list takes the place of your last one, an empty list ends them. Each: `{x, y, z, r, g, b, range, intensity}`, colours 0 to 255 (255 when left out), `range` 0 to 60 m (7), `intensity` 0 to 100,000 (3). At most 16 for all mods together. `false`: none of these shine, your last ones go on until their time is over. `frames` and `missed`: in how many pictures the lights of all mods were drawn, and how many were left out |

**A camera of your own** (1.1, in testing: not seen in the game yet). For arranging, building or looking round: the player flies it, stands still meanwhile, and the keys do not reach the game.

| Function | Permission | |
|---|---|---|
| `vh.hold_camera(camera, [ms])` -> table; or nil, why | natives | starts it, or goes on with it for the next `ms` (1 to 1,000, 500 when left out). Call it again before that time is over, every picture if you like: when you stop, the picture and the player go back by themselves. `vh.hold_camera(nil)` gives them back at once |

The camera: `{x, y, z, pitch, yaw, lens, middle, reach, speed, move, turn, jump}`. Place, `pitch`, `yaw` (radians) and `lens` (degrees) count only when it starts, or in a call with `jump = true`: then it leaps there. It stays within `reach` metres (1 to 200, 30 when left out) of `middle`, a place, which is where it starts when left out. `speed`: metres a second, 0.2 to 10 (3). W, A, S, D or the left stick move it, Space and Q or the triggers lift and lower it, Shift is four times as fast and Alt a quarter; `move = false` stops that, for example while the player chooses in a list. Mouse and right stick turn it unless `turn = false`. All other keys are free for you: ask `vh.key_down`.

You get `{x, y, z, pitch, yaw, lens, turned_pitch, turned_yaw, shown}`. `turned_pitch` and `turned_yaw`: how far mouse and stick turned since your last call, also with `turn = false`: turn a thing with it. `shown` is false for the first moments, until the picture is known to come from it. `nil`: another camera is on, the player has switched *Freecam* on, or the game gives none; then stop. End your work as well when the player is hurt, wanted or called into a mission: the camera does not look at that.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
vh.on_frame(function()
  if not looking then return end
  local c, why = vh.hold_camera({x = at.x, y = at.y, z = at.z + 0.7, reach = 15}, 500)
  if not c or vh.key_down("ESCAPE") then looking = false vh.hold_camera(nil) end
end)
```

**A camera ride** (1.1, in testing: not seen in the game yet). The same camera goes through your points by itself. The menu works out every step, by the real time, so a call of yours that comes late does not make it jerk.

| Function | Permission | |
|---|---|---|
| `vh.play_camera(ride, [ms])` -> table; or nil, why | natives | starts a ride, also in the middle of another or over the camera you hold. `vh.play_camera(true, ms)` goes on with it for the next `ms` (1 to 1,000, 500 when left out): call it again before that time is over. `vh.play_camera(nil)` gives picture and player back |
| `vh.camera_path(ride, [steps])` -> table; or nil, why | | the way of a ride without riding it, for a line on the screen: `{total, times, places}`. `times`: when it is at which point, in ms; `places`: `{x, y, z, ms}` for the start and each of the steps (1 to 200, 60 when left out). Work it out once after a change, not in every picture |

The ride: `{points, soft, even, hand, bars, shows, from, wait}`.

- `points`: 2 to 20 of `{x, y, z, pitch, yaw, lens, world, ms}`, none further than 200 m from the player. `pitch` and `yaw` in radians, `lens` 10 to 120 degrees (50), `world` the pace of the world there, 0.1 to 1 (1), `ms` the time to the next point, 100 or more (2,000). The whole takes 1 to 60 seconds. Two points at the same place are a stop. It turns the short way round.
- `soft = false`: it starts and ends at full speed. `even = true`: one speed along the whole way; the times of the points then only say how long it takes in all.
- `hand`: 0 a tripod, 1 a restless hand (0). `bars`: black bars for a picture of so many to 1, for example 2.39.
- `shows`: what is on the screen until the ride is given back.
  - `"nothing"`: nothing of the menu, no drawing of a mod and no display of the game. `quiet = true` is the older way to say it.
  - `"displays"`: the displays of the menu and the drawings of the mods stay, and the camera is no reason to put them away. No notification, no question, no guide, and not the game's own display.
  - `"all"`: everything, as while the player plays.
  - Left out: as it is, and the displays may step back as with any other camera.
  - `vh.dim` always works. At full black it covers with `"displays"` and `"all"` also what is drawn. *Clean recording mode* hides everything of the menu in each of them.
- `from`: the number of the point it starts at (1). `wait`: ms it stands there first, 2,000 at most.

You get `{at, total, x, y, z, pitch, yaw, lens, shown, done}`: `at` of `total` in ms. Its time runs only once `shown` is true. When `done` is true the camera stands at the last point until you give it back or go on with `vh.hold_camera`, which starts from there. A mission, a load, your death, a switch of characters and the row *Freecam* end a ride; `vh.play_camera(true)` then says why. When the player is hurt or wanted, end it yourself. The pace of the world goes back to 1 with the ride. Without `hand` and a slow world the game itself takes the camera along, evenly also where the scripts miss a picture (in testing). With two points and `soft = false` it goes in one go, the smoothest ride there is; any other ride goes in pieces of a quarter of a second.

```lua
local a = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local ride = {points = {{x = a.x - 6, y = a.y - 6, z = a.z + 1, yaw = -0.8, ms = 4000}, {x = a.x + 6, y = a.y - 6, z = a.z + 2, yaw = 0.8, lens = 35}}}
if vh.play_camera(ride) then
  rides = true
  vh.on_frame(function()
    if not rides then return end
    local c = vh.play_camera(true, 500)
    if not c or c.done or vh.key_down("ESCAPE") then rides = false vh.play_camera(nil) end
  end)
end
```

**What is shown when** (*ME › View*, in testing): the player chooses how much stands on the screen in a fight, at the wheel or in a talk, and what you draw follows by itself: it is shown, faint or away. Do nothing for it. What it counts as goes by the drawing: 3D and flat arrows are a guide, symbols a marker, darts a threat, a box over the whole screen an effect, everything else a display. If that is wrong, call `vh.draw_as` first. A `"warning"` is always there, so keep it for what the player must not miss.

Symbols: `pin`, `cross`, `pill`, `shield`, `flame`, `bars`, `scales`, `anchor`, `hall`, `book`, `bank`, `card`, `coins`, `pump`, `bolt`, `wrench`, `garage`, `drop`, `car`, `key`, `parking`, `gun`, `target`, `shirt`, `bag`, `screen`, `gem`, `scissors`,
`needle`, `dumbbell`, `fork`, `glass`, `cup`, `note`, `ticket`, `trophy`, `star`, `church`, `bed`, `gear`, `bus`, `train`, `plane`, `helicopter`, `boat`, `signpost`, `mask`, `home`, `flag`.

## Events

Mods talk to each other with events, and the menu tells some of its own. Name an event as you like, with up to 128 characters: letters without accents, digits, and the signs `_`, `:`, `.` and `-`. A blank or anything else is an error. Everybody hears every event, so check what you get: `if type(v) ~= "table" then return end`.

| Event of the menu | When | Value |
|---|---|---|
| `player_spawned` | after a load, a death or a change of the character | `{why}`. `why` (in testing: not seen in the game) is `"load"` (the game's loading screen was up, you lived before it, and it is the same character), `"death"` (you were dead and no loading screen came) or `"switch"` (Jason became Lucia or the other way round, alive, without a loading screen). It is missing where nothing says it safely: a loading screen with the other character behind it, a loading screen after a death, a body the menu or a mod changed. So treat a missing `why` as any of the three. The start sends no `player_spawned`: `save_loaded` comes once then |
| `save_loaded` | after a load, when the store of your mod is right again, and once at the start | `{matched, older, asked, day, from, start}` |
| `start_place` | after a load, when the menu has taken the player to the place of the save, or could not (in testing) | `{done, known, x, y, z, car, why}`. `known` false: no place was kept with this save |
| `ledger_new` | something was written into the account book of all mods (in testing) | `{id, mod, pot, sum, why}` |
| `player_died` | | `{}` |
| `entered_vehicle`, `left_vehicle` | the player sits in a vehicle, or no longer | `{}` |
| `wanted_changed` | | `{level, was}` |
| `game_screen` | one of the game's own full-screen parts opens or closes: `shop_menu`, `atm`, `laptop`, `map`, `pause_menu` and others; one without a known name as `0x04802F75` | `{name, open}` |
| `goods_changed` | `vh.goods` has a list now, one with more names, or one in another language | `{}` |
| `menu_opened`, `menu_closed` | | `{}` |
| `scene` | the situation has changed | `{now, was, way}` |
| `game_screen` | a full screen of the game opened or closed: a shop, a cash machine, the map ([Screens](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#screens)) | `{name, open}` |
| `hand_meal` | the player ate or drank something of the game's own out of the hand: bought from a shelf, or picked up | `{kind, what}`: `food` or `drink`, and its name |
| `mod_loaded` | a mod was started | `{mod}`, its folder |
| `interface` | the setup chose a set of displays: which of those that mods draw are to be on | `{arrows, markers, threats, bars, gamehud}`: true or false, and `weather`, `status` = false when these two are not wanted. One that is missing stays as it is: a choice of the player's own only switches on |
| `life_choice` | the setup chose a life in the city: which ready-made choice Better Life takes over. Once for each time it was saved | `{style = "creator" or "roleplay", start, replace, n}`; `start`: from the beginning, `replace`: also over switches the player set there, `n`: counts up |
| `talked` | the player said something to somebody | `{what, mood, first, who}`, `who` is `tostring(ped)` |

`now` and `was` of `scene` are what `vh.scene()` answers, the strongest first: `loading`, `film` (a scene), `pause`, `shop`, `studio`, `menu`, `photo` (free camera or clean mode), `dead`, `arrested`, `dark` (a mod's black screen), `talk` (a panel of ours asks), `fight`, `wanted`, `call`, `phone`, `conversation` (the game's own), `prison`, `mission`, `armed`, `idle`, `calm`. While all is calm and the player does not walk, the word is how they move. `way` always is that: `on_foot`, `driving`, `passenger`, `flying`, `boat`, `swimming`. A situation lasts a few seconds longer than what caused it, so your mod need not wait by itself.

Only changes are told. When your mod starts, look for yourself how things are.

**Parts of Better Life that answer you.** They only hear you while they are switched on. These are the ones most mods need, [the whole table](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#events-between-the-mods) follows below:

| You send | What happens |
|---|---|
| `guide_to` `{name, x, y, z, from, kind}` | *Map markers* leads the player there; `guide_off` `{from}` ends it. `from` is the name of your mod |
| `places` `{from, list = {{name, x, y, z}, ...}}` | *Map markers* offers these places in its list, up to 24 |
| `place_find` `{["for"], kinds, from, to, most, words}` | *Map markers* looks for real places between `from` and `to` metres away and answers with `place_found` `{["for"], list = {{name, kind, what, x, y, ground, open}, ...}}`, the nearest 12, or `most` of them, up to 40. `words`: only places with one of these words in the name. `open`: whether such a place is usually open now, missing when it always is. Kinds: `food`, `shop`, `fun`, `sight`, `hotel`, `service`, `transport`, `help`, `gas`, or a single one like `hospital` |
| `rooms` `{from, part, parts, list = {{id, x, y, z, kind, name}, ...}}` | *Map markers* marks these places on the world map as ones to walk into. It asks with `rooms_ask` while it knows none; one sender at a time |
| `friend_add` `{name, model, who}` | *Friends* gets to know somebody and answers `friend_added` `{who, ok}` |
| `day_line` `{from, text}` | a line for the news of the day |
| `suspect_ready` `{who, from, mine, loose}` | a patrol car of *City services* fetches somebody who was arrested. `mine`: your mod made this person; `loose`: nobody holds them yet. It answers with `suspect_state` `{who, state, text}`: `waiting` or `coming`, `near`, `here` (from now on give them no more tasks), at the end `taken` or `refused`. `suspect_drop` `{who}`: you give up |
| `own_arrest` `{from, level, fine, ride, talk, officer, waits, kneel}` | the player gave up and *City services* takes them to the station: `ride` is `"whole"`, `"part"` or `"skip"`, `officer` the one who saw it, `lent` when that is an officer of your own mod, who comes back to you once the player is led away. It answers with `own_arrest_state` `{state, ...}` again and again; at the station say what came of it with `own_arrest_end` `{how = "fine"}` or `{how = "prison"}`, or call it off with `own_arrest_stop`. `kneel = true`: the player waits on their knees and gets up for the cuffs (in testing). `waits = false`: nobody would fetch the player from the hospital, so a wounded player gets no first aid first. In the hall the player stays in cuffs until then. Before a sentence say `own_arrest_fetch` and wait for the state `fetched`: an officer comes, the picture is dark and the cuffs are off |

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
| `address` | `{from, name, area}` the home the player lives in | home | licence |
| `aid` | `{from, who}` first aid for the person `who` begins | injuries | hospital |
| `aid_handover` | `{id, way, state}` the player went down while officers gave first aid: the ambulance they asked for (`way`: `hospital` or `city`, `id` as in `hospital_ask` or `service_ask`) now comes for `bleeding_out` | city-services | bleeding-out |
| `aid_line` | `{id, what = "press"/"still"/"sit"/"warm"/"talk"/"food"}` on the line to the ambulance `id` you did what the voice told you | hospital | bleeding-out, injuries |
| `aid_taken` | `{who, from}` somebody else looks after this person now | firefights, hospital | injuries |
| `air_done` | `{kind, stars}` an order in the air is finished | air-service | for your own mods |
| `airside` | `{from, who, fields = {{id, name, pass, shown}, ...}}` the airfields the player has a pass for. `pass`: a plane of theirs stands there, on a stand that is paid. `shown`: they identified themselves at the gate, until they leave the grounds for good | my-plane | for your own mods |
| `airside_ask` | `{}` please say `airside` now | for your own mods | my-plane |
| `ambulance` | `{}` medics treated the player: *Injuries* dresses the wounds | bleeding-out, city-services, crew, hospital | bleeding-out, injuries |
| `ambulance_done` | `{wounds, needs}` the answer: how many wounds were dressed, `needs` a clinic all the same | injuries | city-services |
| `apart` | `{from, on, why}` the player is somewhere nobody can come along: in an ambulance, in the dark, under arrest. Said every three seconds while it lasts, then once with `on = false`. `why`: `hospital`, `arrest` or `room`. People who follow the player wait and come back afterwards | city-services, hospital, shops | body-feel, crew, friends, home, night-out, partner, pet, police-supremacy |
| `appeal_ask` | `{id, what, grade, violent, day}` a verdict is to go before the judge again | court, police-supremacy | court |
| `area_name` | `{area, value, known}` every five seconds: the area of the player and their name there, 0 to 100; `known` when anybody knows them there | street-life | backroom, business, home, map-markers, people-talk, planner |
| `arrest_served` | `{from}` the game arrested the player, and they serve the sentence that was offered: nothing of that pursuit stays open | prison | police-supremacy, street-life |
| `at_home` | `{from, id, name, kitchen, desk, gym, dog, workshop, x, y, z}` while the player is at one of their homes, and what stands in it | home | gun-law, needs, street-life |
| `attacker` | `{from, who}` about once a second while somebody goes for the player: `who` is the person as `tostring` gives it. What the player does to them is self-defence | street-life | police-supremacy |
| `bank` | `{loan = {left, days}, limit, rate, offers, bills = {{id, from, what, left, late}, ...}, savings = {id, sum}, frozen, score}` the answer: what the bank knows. `rate`: 0.02 is 2 %, `frozen`: days | economy | shops |
| `bank_ask` | `{from}` asks for `bank` | shops | economy |
| `bank_do` | `{id, act, sum, of, from}` something is wanted of the bank. `act`: `borrow`, `repay`, `pay` (`of` is the bill), `save`, `unsave` (`of` is `savings.id`). The bank moves the money | shops | economy |
| `bank_done` | `{id, ok, why}` the answer to `bank_do` | economy | shops |
| `belt` | `{on}` the seatbelt | hardcore | police-supremacy, traffic-stop |
| `better_state` | `{from, on = {part = true}}` which parts of Better Life run now. Every 5 seconds and at once when it changed; 12 seconds without it mean that Better Life is off, and `on` is empty when it stops | better-life | for your own mods |
| `better_switch` | `{id, on}` please switch this part of Better Life on or off. Send it only after the player pressed something for it | for your own mods | better-life |
| `bill` | `{from, what, amount, kind, offence, t}` a bill for the player. `kind`: `fine`, `medical`, `damage`, `car`, `licence`, `instalment`, `wage`, or none. `offence`: the `id` in the record it belongs to | 26 mods | court, court-office, economy |
| `bills_waiting` | `{from, count, sum}` bills of this part that could not be paid yet and wait: for the one who is played and for the other one together. Sent when the list changes and after a respawn while bills wait; `count = 0` when the last one is paid. With *Economy* on bills go there and nothing waits here (in testing) | bleeding-out, city-services, hardcore, hospital, injuries | bleeding-out, city-services, economy, hardcore, hospital, injuries |
| `bill_drop` | `{from, offence, amount, why}` the bill with this `offence` falls away: the ticket was taken back, or the court found you not guilty. `amount`: what your mod thinks is still open. Paid already or paid later: whoever sent it gives the money back when it hears `record_set` with `paid` | court, police-supremacy, traffic-law, traffic-stop | economy |
| `bleeding_out` | `{guard, floor, down, left}` once a second. `guard`: the player lies on the ground first instead of dying; `floor`: do not take health below it; `down`: they lie there now, `left` seconds | bleeding-out | body-feel, city-services, effects, hardcore, injuries, needs, police-supremacy, street-life |
| `body` | `{on, fit, cold, drunk, stress, look, blood, wet, dirt, chill, breath, recover, fists, heat, craving, power, stamina, lungs, ill, sore, heavy, awake, crash, hold, rhythm}` how the player is. What is switched off in *Needs* is `nil` | needs | 21 mods |
| `bounty_paid` | `{sum, stars, seconds}` somebody was caught | bounty | news |
| `business_state` | `{list = {{id, name, kind, worth, registered, area}}, count, worth, registered, staff}` the shops of the player, every ten seconds and when something changes | business | economy, planner |
| `calm` | `{by}` nerves: 0.1 calms a little, a number below 0 frays them | 21 mods | needs |
| `camp_site` | `{from, for, name, park, free, fee}` the answer to `camp_site_ask`: `for` is who asked, `name` the camp site (missing: it is none), `park` the park it lies in, `free`: the player may stand there without a fee, `fee` in dollars a night | outdoors | camper |
| `camp_site_ask` | `{from, x, y, z}` is there a camp site at this place, and what does a night cost? | camper | outdoors |
| `camper_near` | `{from, x, y, good}` the player stands at their camper van or sits in it, sent every second while they do. `good`: what an hour of sleep is worth there, 1 is a bed at home | camper | home, outbreak |
| `camper_sleep` | `{from}` go to bed in the camper van now, with the hours of the Sleep page. `slept` with `place = "camper"` follows, or a message why not | camper | home |
| `came_back` | `{x, y, z, running}` the player is back at their place | come-back | crew, partner, pet |
| `car_ask` | `{from}` asks for `car_state` | shops, taxi | car-care |
| `car_bought` | `{from, model, name, sum, t, trade, stolen, at}` the player bought a car; `trade`: to sell it again, it needs no papers of theirs; `stolen`: it came without papers and nobody signed for it; `at` = `{x, y, z, h}`: where it stands, and then Market apps keeps it with the player's other cars | backroom, car-dealer, car-trade, market | economy, market, traffic-stop |
| `car_claim` | `{from, fault, sum, car, slow}` the insurer has paid `sum` for the player. `car` (the model key as text) and `slow` (under 25 km/h, nobody hurt) may be missing. `fault`: `own` counts and makes the premium dearer, `other` (somebody else, or a storm) is only written down | car-care, city-traffic, market | economy |
| `car_clean` | `{key, to, wax, from}` this car was washed and paid for elsewhere: the dirt goes down to `to`, 0 to 1; `wax`: for so many kilometres it gets dirty half as fast | shops | car-care |
| `car_facts` | `{from, id, faults}` the answer: what is really wrong with the car of that ad, as `engine`, `tyres`, `frame` or `gears` | car-trade | market |
| `car_facts_ask` | `{from, id}` somebody looks at the car of an ad of *Car trade*, or has bought it: what is wrong with it? | market | car-trade |
| `car_fill` | `{key, share, last, from}` fuel or charge for this car, paid for elsewhere: `share` of a full tank is added; `last`: that was all of it | shops | car-care |
| `car_fixed` | `{from, key, faults, sum}` a workshop put this right on the car with that `key`, for `sum` | car-care | market |
| `car_life` | `{key, km, crashes, services, worth, model}` the life of the car the player sits in | car-care | car-trade, court-office, market |
| `car_life_ask` | `{}` asks for `car_life` | car-trade, market | car-care |
| `car_lost` | `{from, key, at, to}` the player has handed a car over for good: `key` = its model as text, `at` = where it stands, `to` = who has it now. If it is one of their own, it goes off the list | street-race | market |
| `car_mended` | `{from, key, car, at, name, sum}` a garage has mended the car the tow service brought it: engine and tyres are as new. `key`: the model key as text, `car`: `tostring` of the car, `name`: the garage, `sum`: what it cost | city-services | car-care |
| `car_offers` | `{from, list = {{id, model, name, price, state, note, seller}, ...}}` used cars for sale | car-trade | market, phone |
| `car_owned` | `{from, key, model, state, miles, faults, fuel, why}` what a car of the player's own is like, when it is `bought`, `fixed` or `found` by the police (`why`). `state` 0 to 100, `faults` = the ids that are known, `fuel` 0 to 1 or nothing: as it is | market | car-care |
| `car_state` | `{key, model, wheel, still, far, fuel, dirt, wax, fuels, dirts}` the car the player sits in (`wheel`) or got out of last, `far` metres away. `fuel` and `dirt` 0 to 1; `fuels`, `dirts`: whether they are counted. Without a car there is no `key` | car-care | shops, taxi |
| `car_taken` | `{id, from}` you sold this offer: it is taken off the list | market | car-trade |
| `car_theft` | `{id, name, area, signal}` the player reports a car of theirs stolen. `signal`: true when its tracker still sends, so it is found on the next day. Answered by `car_theft_over` within three days of the game | market | police-supremacy |
| `car_theft_over` | `{from, id, found}` the search for a stolen car is over. Where a found car stands is up to whoever sent `car_theft` | police-supremacy | market |
| `car_towed` | `{from, key, at, name, fee, paid}` a car of the player was towed to `name`, a car park or a police station, and stands locked at `at` until `fee` is paid; once more with `paid` when it is | city-services, city-traffic | market |
| `car_wanted` | `{}` asks for `car_offers` | market, phone | car-trade |
| `case_closed` | `{id, title, ending}` a case is over | cases | channel |
| `case_open` | `{id, title}` somebody has a story for the player: the next case comes sooner | bounty, conversations, phone, police-duty, taxi | cases |
| `chaos_started` | `{}` | chaos | news |
| `city_day` | `{day, weekday, holiday, season, payday, closed, pay, next = {name, day}}` what kind of day it is in the city's year. `holiday` is its name or nil, `season` is `race`, `music`, `storm` or nil, `closed`: offices are shut, `pay`: 2 on a holiday; City rhythm adds the other half to every `income` of the kind `wage` itself | city-rhythm | city-services, conversations, court, home, police-supremacy, storm, two-lives, work |
| `city_day_ask` | `{}` answer with `city_day` | city-services, conversations, court, police-supremacy, storm, two-lives, work | city-rhythm |
| `city_hack` | `{what, trace, rank}` the player hacked something: `stall`, `alarm`, `all` or `machine`. `trace`: 0 to 100 | city-hack | for your own mods |
| `city_job_done` | `{}` | city-jobs | news, street-life |
| `city_permit` | `{kind, till}` a permit of the town hall, `kind`: `camping` or `stall`; `till` is its last day (as `S.day()` counts) | city-services | business, outdoors |
| `city_permit_ask` | `{}` asks for `city_permit` | business, outdoors | city-services |
| `claim` | `{from, id, who, what, sum, mine, proof}` a small claim: `mine` is true when `who` owes the player, else they want `sum` from them; `proof` 0 to 2. It never comes into the register | 9 mods | court, court-office |
| `claim_done` | `{from, id, won, sum, why, mine, against}` what came of it. `from` and `id` are those of `claim_open`; `won`: for the player, `sum`: what was paid, 0 for nothing; `mine`: the player was the one who claimed | court-office | neighbours |
| `claim_open` | `{from, id, against, by, about, sum, proof, kind, at}` a small claim for the court office. The player wants `sum` from `against`; or `by` wants it from the player, then `against = "you"`. `proof` 0 to 100, `kind` such as `wage`, `deposit`, `damage`, `repair` or `goods` | business, city-services, court, court-office, home, licence, neighbours, planner | court-office |
| `clinic_done` | `{ok, name, price}` the answer to `clinic_take` | injuries | bleeding-out, city-services, hospital |
| `clinic_take` | `{from, fee}` brings the player to the nearest clinic | bleeding-out, city-services | injuries |
| `collection` | `{have, all, full}` how much of the album is there, and how many groups are complete | collector | planner |
| `community_done` | `{id}` the community service of this verdict is served | city-jobs | for your own mods |
| `contact_call` | `{from, id, act}` the player chose this answer of a contact of yours | city-careers, city-services, phone, shops | 34 mods |
| `contacts` | `{from, list = {{id, name, sub, say, acts = {{act, text, right, confirm, why}, ...}}, ...}}` people for the app Contacts. `why` makes an answer grey and says the reason | 34 mods | city-careers, city-services, phone, rides, shops |
| `contacts_ask` | `{}` tell your contacts now | city-careers, city-services, phone, planner, rides, shops | 34 mods |
| `cooked` | `{from, what}` a meal from the player's own kitchen | home, needs | friends |
| `counter` | `{from, kind, name, items}` what you offer at such a counter in *Shops and counters*, the answer to `counter_ask`. `items` as in `web_site`; `leave = true` on an item: the page closes, the player goes to do it | economy, injuries, licence | shops |
| `counter_ask` | `{kind}` the player stands at a counter in a room they walked into: who has something for it? `kind`: `school`, `insurance`, `practice`, `law`, `jobs`, `homes`, `town` | shops | economy, injuries, licence |
| `counter_do` | `{from, kind, act, dir}` the player chose this at the counter; `from` is the mod whose item it is | shops | economy, injuries, licence |
| `counter_said` | `{from, text, ok}` what the person at the counter says to it | economy | shops |
| `courier_delivered` | `{}` | courier | news, street-life |
| `course_ask` | `{}` which courses are done? Answer with `courses` | city-careers | work |
| `course_done` | `{from, points, id, name, day}` a course is done. Without `id` it is a driving course and takes `points` away; with `id` it is one for `courses` | city-careers, licence, outdoors, traffic-law, work | court, gun-law, licence, police-supremacy, traffic-law, work |
| `courses` | `{who, list = {{id, name, day}, ...}}` the courses this character has passed: `forklift`, `first-aid`, `guard`, `lorry`, `catering`, `school-1` to `school-4`, `hunting` | work | city-careers |
| `court_state` | `{from, summons, due}` every five seconds while Record and court is on. `summons`: it brings open matters before a judge. `due`: a hearing is about to begin or goes on, so the key at the door of the court is its own | court | police-supremacy, shops |
| `craft` | `{from, kind, list = {{name, who}, ...}}` the boats (`kind` `boat`) or the planes and helicopters (`plane`) the player owns, of both characters: the whole list, when it changes and when you ask | my-boat, my-plane | planner |
| `craft_ask` | `{}` asks for `craft` | planner | my-boat, my-plane |
| `crew_add` | `{who, name, model, trade}` somebody wants to join the crew | friends, prison | crew |
| `crew_added` | `{who, ok, why}` the answer | crew | friends, prison |
| `crew_ask` | `{}` asks for `crew_list` | big-jobs, hospital, street-race | crew |
| `crew_called` | `{}` | crew | news |
| `crew_list` | `{members = {{name, model, trade, second, loyal, here, away}, ...}}` | crew | big-jobs, hospital, street-race |
| `crew_paid` | `{good, all}` a job is over: how it went, and whether everybody got their share | big-jobs | crew |
| `crew_race` | `{on}` a crew member drives with the player: the others stay away | street-race | crew |
| `crime_scene` | `{id, from, kind, at, reach, state, why, dead, hurt, area, day, finds, solved, text}` a place the police close off, at each change and every three seconds while the player is near. `state`: `closing`, `closed`, `opening`, `over`, or `none` with `why`. `reach`: metres to each side. A place the player leaves goes on without them and may be told as `closing` again with the same `id` | crime-scene | cases, city-traffic, news, police-duty |
| `crime_scene_ask` | `{id, from, kind, at, dead, hurt, text, mine}` please close this place off. `kind`: `murder`, `shooting`, `robbery`, `arson`, `hit_and_run` or `assault`. Only for something bad: somebody dead or badly hurt. `mine`: the player is part of it. The answer is `crime_scene`; `none` because the police are after the player means later: it is closed off when they are not | firefights, police-duty | cases, crime-scene, news |
| `crime_scene_find` | `{id, from, n, what, text, points, about}` forensics found something. `what`: `casings`, `blood`, `print`, `tyre`, `phone`, `camera`, `cloth` or `witness` (somebody told an officer); `points` 0 to 30: how much it says about who it was; `about`: `player` when they did it, else `other` | crime-scene | cases, news |
| `crime_scene_quote` | `{id, from, who, answer, text, area, day}` somebody said this to the press at the tape. `who`: `player`, `officer`, `witness` or `family`; `answer`: `saw`, `nothing`, `no_comment`, `lie` or `proud` | crime-scene | news |
| `crime_scene_result` | `{id, from, kind, state, text, area, day}` a day or more later: `caught`, `known` or `cold`. A mod that found out who it was may send it itself, then nothing else comes for this `id` | cases, crime-scene, police-duty | cases, crime-scene, news |
| `critical` | `{}` the player will not make it without help | injuries | city-services |
| `cuffs` | `{who, from, on}` this person is in handcuffs, or no longer. So two mods never put them on the same person | city-traffic, conversations, crime-scene, partner, police-duty, police-supremacy, street-life | city-traffic, conversations, crime-scene, partner, police-duty, police-supremacy, street-life |
| `custody` | `{on, place}` the player serves a sentence | prison | 36 mods |
| `dancing` | `{from, on, style, strength}` the player dances, or stops: `style` `"hiphop"`, `"latin"`, `"rock"`, `"techno"` ..., `strength` 1 to 4. Whoever sends it looks after the people who join in; others leave them alone, and may let guests of their own dance | night-out, street-life | street-life |
| `date_add` | `{from, id, title, day, hour, at, visit}` a date for the calendar. `visit`: the player has to be there, so nobody else asks for one on that day. `day` counts the days of the game, `at` is a place `{x, y, z}` or missing | 27 mods | 9 mods |
| `date_ask` | `{}` tell your dates again | 9 mods | 23 mods |
| `date_drop` | `{from, id}` this date is off | 25 mods | 9 mods |
| `date_due` | `{from, id, title, minutes}` a date is near, about six real minutes before | planner | for your own mods |
| `day_ask` | `{peek, from, ideas}` a line about today, please, as `day_line`. `ideas`: *Home and sleep* wants the ideas for the day in its report as well. With `peek` it is only a look: do not begin a new count | better-life, city-services, come-back, home, phone | 28 mods |
| `day_line` | `{from, text}` one line for the news of the day | 34 mods | better-life, city-services, come-back, home, phone |
| `deed` | `{what, points, seen, who, from, day, hour, area, at}` something the player did, good or bad. `points` is what it does to their name. `seen`: `officer`, `witness`, `camera` or `nobody`; what nobody saw does not count. `{points}` alone is enough | 47 mods | 13 mods |
| `description` | `{from, clothes, car}` bounty hunters know this about the player: true or false for each | bounty | wanted |
| `dialogue` | see [Conversations](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#conversations-for-missions-of-your-own) | for your own mods | conversations |
| `dialogue_choice` | `{id, step, choice}` see there | conversations | for your own mods |
| `dialogue_over` | `{id, how, choice}` see there | conversations | for your own mods |
| `dialogue_refused` | `{id, why}` see there | conversations | for your own mods |
| `dialogue_started` | `{id}` see there | conversations | for your own mods |
| `dialogue_stop` | `{id}` see there | for your own mods | conversations |
| `diary_line` | `{from, text}` a sentence for the player's diary, as the player would write it ("Paid the rent"). The same sentence stands there once a day | 16 mods | planner |
| `doc_do` | `{from, id, act}` the player pressed a button on a paper of yours | city-services, phone, shops | 14 mods |
| `docs` | `{from, list = {{id, group, name, sub, tone, items, app, path}, ...}}` papers for the app Documents. `items` is the page, see below; an empty list takes yours away | 25 mods | city-services, inventory, licence, phone, shops |
| `docs_ask` | `{}` tell your papers now | city-services, inventory, licence, phone, shops | 25 mods |
| `dog_alert` | `{x, y, z, from}` something is coming there: a dog at your side turns to it and growls | outbreak | pet |
| `dog_alerted` | `{from, name}` the dog has done it; `from` is who asked. No dog, no answer | pet | outbreak |
| `dog_home` | `{on}` the dog stays at home | pet | home |
| `dog_trail` | `{x, y, z, from}` sends the dog ahead to this place | cases, police-duty, riddles | pet |
| `dog_trail_done` | `{from, ok}` it is there, or there is no dog | pet | cases, police-duty, riddles |
| `dog_work` | `{from, what, who, x, y, z, there}` the dog holds somebody (`what` "hold") or sniffs at a person or a car ("sniff"); `there`: is there something to find | police-duty | pet |
| `dog_work_off` | `{from}` the work is called off | police-duty | pet |
| `dog_worked` | `{from, what, ok, found}` how the work ended | pet | police-duty |
| `dog_working` | `{from}` the dog has begun | pet | police-duty |
| `door_set` | `{id, locked}` the player locks or unlocks a door. `id` is the text of the number of `vh.doors_near` | doors | home |
| `drive_me` | `{from, why, agreed}` the player must not drive any more (`why`: `drunk` or `licence`). Whoever is with them and can drive offers to take the wheel, and answers with `drive_me_state`. With `agreed` the player has said yes already: do not ask again, answer within 1.5 seconds | traffic-stop | partner |
| `drive_me_state` | `{ok, why}` the answer, once the player has said yes or no; at once when nobody is there (`nobody with you`, `busy`, `a mission`, `off`) | partner | traffic-stop |
| `driving_style` | `{from, score, minutes}` how the player drives, 0 to 100 | traffic-law | economy |
| `duty_badge` | `{from}` the player is on duty as an officer, said every three seconds: a police uniform is a real one meanwhile | police-duty | police-supremacy |
| `duty_force` | `{from, ped}` the player was sent after this armed person as an officer, said every two seconds: fighting them is no crime | police-duty | police-supremacy |
| `duty_hint` | `{from, name}` somebody the player once let go has heard something: the mod that keeps who got away tells where one of them is | street-life | police-duty |
| `duty_memory` | `{from, how, key, name, what, fair, area, hot, kin}` something a person will remember of the player as an officer. `how`: `ticket`, `arrest`, `hurt`, `dead` or `mercy`; `key`: the look, a model as text; `kin`: it is somebody of the family who comes. Street life keeps them on its list and sends them days later | police-duty | street-life |
| `duty_role` | `{from, role, on}` the player is on duty as `police`, `fire` or `medic`: said every 3 s while it is so, and once with `on` = false at the end | city-jobs, police-duty | city-services, city-traffic, crime-scene, licence, street-life |
| `economy` | `{owe, parts, late, lates, points, score, broke, papers, licences, pay, cost, pays, balance, shops, debt}` every few seconds. `parts`: dollars still to pay in instalments; `owe` is 0 then, but nothing is settled. `lates`: the bills that are late, each `{from, what}`. `debt`: dollars owed for bills, a loan and instalments, for whoever lends as well. `pay` and `cost` are factors: multiply a wage by `pay`, or by `pays[your folder]` where it is there, and a price by `cost`. `papers`: `{licence, suspended, kind, allowed, registered, insured, gun, forged, forged_gun, mine, points}`, `licences`: `{car, boat, pilot, gun, points, suspended, permit, fines}`. `papers` are about the car the player sits in; on foot ask `insured`: `{health, car, cars, every}`, where `cars[string.format("%X", vh.model_key(car))]` is true for each car in their name, and `every`: papers are not needed, so every car is covered | economy | 33 mods |
| `estate_guests` | `{from, list = {{place, name, x, y}, ...}}` what of the player stands at a property of theirs now: the whole list each time, up to 40. `place` is an `id` of `estate_places`. The page of the property shows the names, and it can't be let out while something stands there | business, my-boat, my-plane | home |
| `estate_places` | `{from, who, list = {{id, kind, name, x, y, z, h, r, spots, free}, ...}}` the land, docks and airfields the player owns and has not let out: the whole list, sent when it changes, after a load and when you ask. `who`: `jason`, `lucia` or `you`. `kind`: `airstrip`, `helipad`, `hangar` (planes and helicopters), `dock`, `boathouse` (boats), `shop` or `plot`. `spots = {{x, y, z, h, size, chosen}, ...}`: where one thing each stands, `size` `small`, `medium` or `large`, headings in radians; `chosen`: the player picked it on the spot, else it is worked out from the map, so look at the ground before you put something there. What stands within `r` metres of `x`, `y` pays no rent and is safe. Gone from the list: sold or let out, and what stands there is parked in the open | home | business, my-boat, my-plane, outdoors |
| `estate_places_ask` | `{}` asks for `estate_places` | business, my-boat, my-plane, outdoors | home |
| `event_given` | `{id, kind, who, car}` the answer to `event_take`: from now on this person (`tostring`) is yours, with the car they sit in | city-traffic, street-life | police-duty |
| `event_running` | `{id, kind, at, who, car}` a scene is running: start none beside it. *Street life* and *City traffic* also say what it is (`kind`: `snatch`, `fight`, `mugger`, `quarrel`, `thief`, `rage` and others), `at` = `{x, y, z}`, and who and which car it is about (`tostring`); the others give `id` only | 16 mods | city-services, city-traffic, come-back, conversations, gun-law, injuries, police-duty, street-life |
| `event_take` | `{id, kind, from}` the player on duty takes over whoever did it in the scene `id` (`snatch`, `fight`, `mugger`, `thief` or `rage`). The scene ends without a word and answers with `event_given`; no answer: it did not happen | police-duty | city-traffic, street-life |
| `expense` | `{from, what, sum, kind, free}` money the player spent with your mod. `kind` sorts it: `invest`, `car`, `home`, `health`, `food`, `fun`, `law`, `way` or `dark`, else it is sorted by who sends it; `free` = you sent `untaxed` for the same money. *Economy* shows it under *Money at a glance*; for a firm of your own (*Small businesses* and some jobs) it comes off the tax, but not `invest` | 59 mods | economy, gun-law |
| `fed` | `{food, drink, alcohol, kind, what}` the player ate or drank: 0 to 1 for each, all may be missing | 11 mods | hospital, injuries, needs, partner |
| `fight` | `{from, n, began}` every second or two while people fight the player: how many, and who fired first, `they` or `you`. `n = 0`: it is over | firefights | gun-law |
| `fight_over` | `{from, began, down, hurt, gave_up, fled, shots, executed, at, area}` once, when a fight with the player is over, eight seconds after the last one, up to half a minute later while somebody still has their hands up. `began`: `they` or `you`. `down`: dead, `hurt`: under half their health. `shots`: hits on people who had given up, `executed`: how many of them died of it. `lost = true`: the player died in it; the summary goes out in that moment (in testing) | firefights | news |
| `fire_job` | `{on}` the player works for the fire service | city-jobs | city-services |
| `fishing` | `{from, on, boat, caught}` the player is fishing, said again every few seconds while it is so; `boat`: out on the water, `caught`: something was caught just now | harbour, outdoors | licence |
| `first_aid` | `{from, who, skill, people, on}` somebody kneels beside the player and gives first aid, said once a second; three seconds of silence or `on = false` is the end. `who`: `player`, `skill`: `officer`, `medic` or `lay` | city-services | injuries |
| `first_aid_ask` | `{from, who, cause}` for a minute the player may give first aid to this person (`tostring` of the person), such as the suspect they shot on duty | police-duty | injuries |
| `first_aid_state` | `{who, from, state, again, name, chance}` what the first aid does. `who`: `player`, or `tostring` of the person. `state`: `begins`, `held` (nothing bleeds until the ambulance), `slowed`, `failed`, `scene` (nothing bleeds, no value changes) or `over`; `again`: there is one more try | bleeding-out, injuries | city-services |
| `flash_answer` | `{}` the car ahead has seen the flash | city-traffic | first-week |
| `forged` | `{what}` the player has forged papers now: `car` or `gun` | backroom | economy, gun-law, licence |
| `forged_found` | `{what}` they were found out and taken away | backroom, gun-law, police-supremacy, traffic-stop | economy, gun-law, licence |
| `friend_add` | `{name, model, who}` *Friends* gets to know somebody | conversations, night-out, rides, street-life | friends |
| `friend_added` | `{who, ok}` the answer | friends | conversations, night-out, rides |
| `game_arrested` | `{from}` the game itself arrested the player: our own police stop looking for them, and nothing of that pursuit stays open | police-supremacy | street-life |
| `gamehud_away` | `{}` a set of displays was chosen that stands in for the game's own: they go | better-life | gamehud |
| `garage` | `{from, cars = {{id, ref, model, name, state, miles, faults, worth, swap, less, past, km, crashes, services, why, each, left, lease, over, near, where}, ...}, shop = {{model, name, class, mph, price, worth}, ...}, terms, busy, closed, out}` the cars of the player, the new cars there are, and what the bank wants. `why`: this car cannot be given away now | market | car-dealer, night-out |
| `garage_ask` | `{from, classes}` asks for `garage`; `classes`: which new cars it should list | car-dealer, night-out | market |
| `garage_buy` | `{from, id, car, price, sum, each, days, lease, swap, off, at}` the player signed for this car of yours. `id` is the deal and never works twice; `swap`: the `id` of their car in part exchange, `off`: what it takes off the price; `at` `{name, x, y, z}`: where the car waits to be driven away when it was not shown, or `seller`: beside a road | car-dealer | market |
| `garage_do` | `{from, car, act, fault}` for a car of the player: `fix` puts a fault right for nothing, `fault` breaks something, `found` shows a hidden one | car-dealer | market |
| `garage_found` | `{id, ref, name, fault, text, cost}` a fault that nobody had mentioned has shown itself | market | car-dealer |
| `garage_gone` | `{id, ref, why}` this car is no longer the player's: `sold`, `swapped`, `seized`, `missed` (instalments), `over` (a lease), `stolen` or `undone` (an older save) | market | camper, car-dealer |
| `garage_lease_over` | `{id, ref, name, rest, till}` a lease is paid: until the day `till` they keep the car for `rest` or give it back | market | car-dealer |
| `garage_show` | `{from, id, car, seller}` a car of yours is to stand in front of the player; three minutes at the wheel are theirs | car-dealer | market |
| `garage_show_end` | `{from, id}` take it away again | car-dealer | market |
| `garage_state` | `{id, state, why, car}` the answer to `garage_buy`: `busy`, `yours` or `failed`. `car` is its `id` at Market apps | market | car-dealer |
| `garage_view` | `{id, what, x, y, z, lost, why}` how `garage_show` goes on: `here`, `no`, `looked`, `driving`, `driven`, `back` (`lost`: how much of its body is gone, 0 to 100) or `over` | market | car-dealer |
| `gave_up` | `{from, level}` the player gave up to the police with so many stars; the stars are cleared right after it, so nobody need take that for a getaway. What comes of it (`own_arrest`, `prison_offer`, a fine) follows | police-supremacy | bounty, police-supremacy |
| `lies_down` | `{down}` once a second while the player lies on the ground and bleeds, and once with `down = false` when that is over. Nobody starts anything with them meanwhile | bleeding-out | for your own mods |
| `go_down` | `{from, why}` hunger or thirst took what `bleeding_out` leaves (`floor`): the player goes down there as after a hit. From `injuries`: a hit that is critical at once | injuries, needs | bleeding-out |
| `groceries` | `{list = {{id, name, n}, ...}, where}` food was brought; `where` is `home` | home, market, outdoors, two-lives | home, needs |
| `going_home` | `{from, how}` the player goes home (`home`) or to bed (`sleep`), a moment before the screen goes dark: whoever is with them says good night | home, needs, shops | friends, night-out, planner |
| `guide_off` | `{from}` ends your `guide_to` | 32 mods | collector, map-markers |
| `guide_to` | `{name, x, y, z, from, kind}` leads the player there | 48 mods | map-markers |
| `gun_ban_lift` | `{why, id}` the gun ban is over. `why`: `pardon` or something else. When another entry still asks for a ban, `gun_ban_set` follows at once | court, police-supremacy | gun-law |
| `gun_ban_set` | `{days, good, why, id, exact, more}` no gun for so many days, or with `good` until a pardon. `exact`: count from today, also when that is less than before. `more`: the ban behind this `id` lasts so many days longer than it did, and nothing is begun anew | court, police-supremacy | gun-law |
| `gun_buy` | `{key, name, class, price, from}` before your mod sells a gun: wait a second for `gun_buy_answer`, no answer means yes. `key` is the weapon's hash | backroom, shops | gun-law |
| `gun_buy_answer` | `{key, ok, why, wait, for}` whether the player may buy it, the reason with what to do about it, and the days until it is released. `for` is the `from` of the question | gun-law | shops |
| `gun_found` | `{from, key, what, searched, closely, who}` your officer looked at a gun of the player: the fine, the record and the rest follow by themselves. `searched`: pockets and car as well, `closely`: a forged permit is noticed | police-supremacy, traffic-stop | gun-law |
| `gun_got` | `{key, from, hot}` your mod has just handed the player a gun. `hot`: it was used in a crime | backroom | gun-law |
| `gun_law` | `{mode, who, classes, ban, list, now, permit}` the gun permits, every ten seconds and when something changes. `mode`: `consequences`, `locked` or `strict`. `classes`: `{free, own, carry, hunting, guard, collector}`, each `none`, `applied`, `valid`, `rests` or `expired`. `ban`: `{till, why, left}`, `till` a day or `good`. `list`: `{{key, name, class, since, state, why}, ...}`, `state` is `free`, `waiting` or `locked`. `now`: what an officer finds at this moment, `{hand, carried, crew}`, a gun as `{key, name, class, what, ok, grade, fine, say, todo}`. `off = true`: the last one, the part goes | gun-law | 10 mods |
| `gun_law_ask` | `{}` asks for `gun_law` | shops, traffic-stop | gun-law |
| `gun_wear` | `{from, shots, risk}` the gun in the player's hand: shots since it was cleaned, and how likely a shot jams, 0 to 4 in a hundred | hardcore | weapon |
| `guns_free` | `{from}` every few seconds while your mod runs a fight: permits do not count in it | arena, big-jobs, bounty, chaos, crew, outbreak, police-duty, sandbox-guns | gun-law |
| `harbour_done` | `{kind, stars}` an order at the harbour is finished | harbour | for your own mods |
| `headlines` | `{list = {{text, kind, area, day, side, step}, ...}}` once a minute: what the city talks about. `side`: 1 or -1 when the story is about you, else 0. `step`: how well the paper knows you, from 2 on by your face | news | conversations, economy, home, market, people-talk, phone, planner |
| `health_taken` | `{by}` your mod just took so much of the player's health itself: that was no hit. Send it while `bleeding_out` says `guard` | effects, hardcore, hospital, injuries, needs, outbreak | bleeding-out |
| `home_folk` | `{from, list}` the homes of the player: `{k, name, x, y, z, safe, area, people = {{name, mood, her}, ...}}`. `x`, `y`, `z`: the door, or the place on the list as long as nobody was there; within `safe` metres of it (40) no parked car is stolen; `people`: the two neighbours that Home and sleep knows. Also when a home is bought or sold; an empty list when there is none | home | neighbours, news, outbreak |
| `home_folk_ask` | `{}` which homes are there? | neighbours, news, outbreak | home |
| `home_lost` | `{from, name, last}` the bank has taken a home of the player. `last`: no roof of their own is left | home | friends |
| `home_mood` | `{k, i, by}` neighbour `i` (1 or 2) of the home `k` likes the player better or worse by `by` | neighbours | home |
| `home_party` | `{from, k, late}` a party in the home `k`; `late`: at an hour when others sleep | home | home, neighbours |
| `home_things` | `{home, pets, seats, beds}` the furniture the player placed in the home `home` (the same key as `k` above) stands there now: three lists of places `{id, x, y, z, h}`, `z` at the foot, `h` the direction in radians one looks from it. A seat also has `seats`, for how many, and `chair` when it is a small one. Said once it stands, after every change and every 30 seconds; with empty lists when it is put away | home | home |
| `home_watch` | `{from, k, till, name}` somebody keeps an eye on the home `k` until that day: no burglars | neighbours | home |
| `homes` | `{value, count, kinds}` what the player's homes and land are worth together, how many homes they are, and how many of each kind: `kinds = {flat = 1, dock = 1}` | home | economy, first-week, friends, planner |
| `hospital_ask` | `{id, from, who, ped, ours, hurt, at, lying, incident}` somebody needs a hospital. `who`: `player` or `person`, `ped` is `tostring` of the person, `ours`: your mod made this person (without it somebody whom the game counts as one of the story is refused), `hurt` 0 to 100, `at` the place. `lying`: the player cannot stand, so nobody is asked anything `incident`: the id of a shared scene: the medics wait until it is safe | 11 mods | city-jobs, hospital |
| `hospital_bill` | `{amount, ours}` what the hospital wants after a death; with `ours` *Hospital* sends the bill itself. *Hardcore* sends the same number as `sum` as well, as it always did | hardcore, hospital, injuries, prison | hardcore, hospital |
| `hospital_guard` | `{state, officer}` officers have the player in the hall of a hospital: `there` behind them, `led` cuffed and on the way out, `out` in front of the house, where `officer` holds them | hospital | police-supremacy |
| `hospital_state` | `{id, state, who, place, cost, billed, care}` the answer: `none`, `coming`, `waiting` (at a scene of the city that is not safe yet), `loading`, `driving`, `arrived`, `treated`, `over`; for somebody `lying` also `lifting` and `dark`, when they are moved. After a death `waking`, at once: *Hospital* brings the player to a hospital, so nobody else does. With `billed` the bill is on its way already | hospital | 18 mods |
| `hospital_stop` | `{id}` whoever asked does not need the ambulance any more | bleeding-out, city-services, firefights | hospital |
| `hunt` | `{from, on, licence, season = {{animal, open, left}, ...}, taken = {{animal, day}, ...}}` hunting as the rangers see it. `licence`: `none`, `valid` or `rests`; `left`: days until the season opens or closes; `taken`: the last seven days. Only while the hunting rules of *Outdoors* are on | outdoors | for your own mods |
| `hunt_ask` | `{}` asks for `hunt` | for your own mods | outdoors |
| `incident_done` | `{id, from, what, n, text}` a part of the work at a scene is done, by the player or by somebody of your mod. `what`: `danger`, `fire`, `trapped`, `hurt` (`n` of them, 1 without it), `road`, or `cause` with `n` = 1 when it was a crime and the police have to come | city-jobs, police-duty | city-services, crime-scene, news |
| `incident_open` | `{id, from, kind, at, hurt, trapped, fire, danger, mine, text, who, ours}` something has happened that needs more than one service. `kind`: `crash`, `fire`, `violence`, `collapse` or `rescue`; `hurt` and `trapped` are numbers, `fire` and `danger` yes or no; `mine`: the player called; `who`: `tostring` of the hurt people, `ours`: your mod made them. *City services* sends police, fire service and medics in the right order and answers with `incident_state`; nobody answers without it. A second one within 45 m joins the first | city-jobs, city-traffic, police-duty | city-services |
| `incident_over` | `{id}` whoever opened a scene calls it off | city-jobs, city-traffic, police-duty | city-services |
| `incident_state` | `{id, kind, at, state, why, danger, fire, hurt, trapped, text, police, fire_crew, medic, mine}` how a scene stands, at each change and every 3 s. `mine`: you caused it. `state`: `open` (dangerous, nobody but the police goes near), `safe`, `clear` (nobody needs help any more), `over`, or `refused` with `why`. `police`, `fire_crew` and `medic`: `none`, `called`, `coming`, `waiting` (for the police), `here`, `done`, or `you` when that is the player's work | city-services | city-jobs, city-traffic, crime-scene, hospital, news, police-duty, police-supremacy |
| `incident_take` | `{id, from, role, on}` the player on duty takes the work of `role` (`police`, `fire`, `medic`) at a scene, or gives it back with `on` = false. Taken by nobody within 45 s, the city sends its own | city-jobs, police-duty | city-services |
| `income` | `{from, what, sum, kind, cost}` money the player earned with your mod, told when it is paid. `kind`: `wage`, `shop`, `sale`, `rent`, `prize`, `gift` or `dirty`; `cost`: what the thing had cost them. *Economy* reckons the tax from it | 48 mods | channel, city-rhythm, economy, hardcore, home, news, planner, two-lives |
| `indicators` | `{from, side, off}` the player set an indicator, `side` = `left` or `right`; without `side` it went off. `off`: nobody tells it any more | car-care | traffic-law |
| `inside_ask` | `{}` which rooms can a mod bring the player into? The answer is `inside_state` | city-careers, court, prison | shops |
| `inside_go` | `{from, id, spot, people, text}` bring the player into the room `id`: `church`, `court`, `class`, `cell`, `canteen` or `work`. `spot`: the place in there to stand at; `people`: names of places where somebody shall stand; `text`: words on the dark picture. Or `room` instead of `id`: one of the list `rooms`, as an empty one without anybody at work, whatever the hour; `wait`: ms (3000 at most) the picture stays dark once they are in. They stay in there, without a key at the door, until `inside_leave`. The answer is `inside_ready` | city-careers, court, outbreak, prison | shops |
| `inside_hold` | `{from}` every five seconds while your mod keeps the player in a room: after twenty without it the door opens | city-careers, court, outbreak, prison | shops |
| `inside_leave` | `{from, to, here}` let the player out: to where they came from, or to `to` = `{x, y, z, h}` with the height of the ground. `here`: let go on the spot, your mod moves them itself | city-careers, court, outbreak, prison | shops |
| `inside_left` | `{["for"], id, why}` the player is out of the room. `why`: `done`, `mission`, `fell`, `switch`, `load`, `dead`, `moved` or `stopped` | shops | city-careers, court, outbreak, prison |
| `inside_ready` | `{["for"], id, ok, why, spots}` the answer to `inside_go`, always. Not `ok`: they stand where they stood, `why` says what was wrong. `spots`: every place of the room by its name, `{x, y, z, h}` with the height of the floor. For a `room` also `use`, what kind it is, `name`, and the spots `door`, `back`, `left`, `right` and mostly `counter` | shops | city-careers, court, outbreak, prison |
| `inside_state` | `{from, list}` the names of the rooms there are now; empty when they are switched off | shops | city-careers, court, prison |
| `item_added` | `{id, kind, n, at, why}` something new lies in the inventory: `kind` its name there, `why` `pick`, `add` or the mod it came from | inventory | for your own mods |
| `item_leaves` | `{hash, n, why}` so many of a thing of the game are being booked out of the bag (below 0) or into it. The count will change, and nobody has used one. `n` 0: that is over | inventory | injuries, needs |
| `item_moved` | `{id, kind, n, to}` the player put something into another place | inventory | for your own mods |
| `item_removed` | `{id, kind, n, why}` something left the inventory: `why` `drop`, `use` or `take` | inventory | for your own mods |
| `item_used` | `{id, kind, hash, name}` one was eaten, drunk or used in the inventory and is out of the bag: whoever knows what it does does it now, once | inventory | injuries, needs |
| `items_changed` | `{at}` something in the inventory is different, at most four times a second | inventory | for your own mods |
| `job` | `{who, has, id, firm, title, boss, since, trial, wage, next = {day, minute}, missed, guard}` the steady job of the character being played: the answer to `job_ask`, when it changes and every ten seconds. With `has = false` there is none. Days are day numbers, `minute` counts from midnight, `wage` is the pay of the last shifts, `guard` says that the contract counts for a gun permit | work | city-careers, planner |
| `job_ask` | `{}` what work do you have? Answer with `job_offer` | conversations, map-markers, news, phone, planner, prison, work | 13 mods |
| `job_change` | `{who, id, what, why}` something about the steady job. `what` is `hired`, `trial_over`, `raise`, `missed`, `warned`, `sacked` or `left` | work | court-office, friends, planner |
| `job_offer` | `{from, id, title, pay, minutes, place, at, need, rank, ranks, ok, why}` one offer. With `ok = false` it is shown with the reason `why` | 13 mods | conversations, economy, map-markers, news, phone, planner, work |
| `job_on` | `{from, id, on}` a job begins (`on = true`) or is over. Do not offer or start another one meanwhile | 15 mods | 11 mods |
| `job_over` | `{from, id, title, pay, good, stars, minutes, why}` once for each job, done or broken off. `stars` 0 to 5. `why`, when it went wrong for a reason the boss should know: `drunk`, `arrested`, `licence` or `never came`; `cut short` (with `good = false`) when the job was called off and it is nobody's fault: Work then takes nothing from the name and moves a steady shift (in testing) | 14 mods | 15 mods |
| `job_reference` | `{who, firm, text, good}` what a firm writes when somebody goes | work | for your own mods |
| `job_take` | `{from, id}` start it, as if the player had pressed your row | conversations, news, phone, planner, work | 15 mods |
| `job_trouble` | `{from, id, what, grade}` something in a shift came out later. The firm warns, from grade 3 it lets the player go, and so it does after one warning too many. Grade 0 is only a remark | city-careers | work |
| `known` | `{list = {{id, name, model, place, hour, note, mood}, ...}}` people the player knows | conversations | gun-law, partner, planner, prison, rides |
| `known_add` | `{from, who, name, model, note}` the player got to know somebody | 15 mods | conversations |
| `known_ask` | `{}` asks for `known` | gun-law, planner, prison, rides | conversations |
| `laid_low` | `{from, k, hours}` the player hid until every star was gone, without help from anybody else. `k`: where; `hours`: how much sooner the police forget the clothes and the car (a face a third of it) | home | police-supremacy |
| `larder` | `{id, ok, what}` the answer to `larder_ask`: what was cooked, its things are gone from the kitchen; `ok = false`: there is not enough for a meal | needs | home |
| `larder_ask` | `{from, id}` cook a meal out of the player's own kitchen, please | home | needs |
| `letter` | `{from, id, sender, subject, text, due, answers = {{id, text}, ...}, registered, app, path}` a letter through the one post. `due`: the day by which it wants an answer, it stands in the planner; at most three answers. `registered`: fetched at the post office, or read out on the phone. A letter with the same `from` and `id` replaces the old one | business, city-services, court-office, home, licence, neighbours, planner | city-services |
| `letter_answer` | `{from, id, answer}` the player answered; `answer` is the `id` of one of your answers. Once for each letter | city-services | business, city-services, court-office, home, licence, neighbours, planner |
| `letter_drop` | `{from, id}` nobody waits for an answer any more | business, city-services, court-office, home, licence, neighbours, planner | city-services |
| `letter_kept` | `{from, id}` the post has it. When this does not come within half a second, send the same as `mail` | city-services | business, city-services, court-office, home, licence, neighbours, planner |
| `letter_late` | `{from, id}` the day is over and nobody answered | city-services | for your own mods |
| `letter_read` | `{from, id}` it was delivered: fetched, read out, or put through the door after five days | city-services | for your own mods |
| `licence` | `{kinds, classes, need, allowed, points, limit, till, id_card, name, card, forged, lesson, probation, suspended, permit, papers}` every ten seconds. `kinds`: `{car, boat, pilot, gun}`, each `valid`, `none`, `suspended` or `expired`. `permit`: the gun permit as it is kept, `{who, have, fake, check, hold, why, age, ver}`. `papers`: `{id, passport, fishing}`, each `valid`, `none`, `expired`, `suspended` or `lost`; `id_card`: an identity card or a passport that counts is there. Nobody tells it: everything counts as valid | licence | 18 mods |
| `licence_ask` | `{}` asks for `licence` | shops, traffic-stop | licence |
| `licence_set` | `{points, suspend, kind, why}` points for the licence, or `suspend` days without it. `kind`: `gun` for the gun permit | court, outdoors, police-supremacy, traffic-law, traffic-stop | economy, gun-law, licence |
| `life_news` | `{from, to, text}` a sentence about what the one of the two did, for the moment the other one is played: `to` is `jason` or `lucia`. Send it about 1.5 s after the change | planner | two-lives |
| `life_news_kept` | `{["for"], to}` the answer: it is among the lines told at the change. Without it, say it yourself | two-lives | planner |
| `life_over` | `{days, good, bad, earned, who}` a run of *One life* is over. `who` is `jason`, `lucia` or `you` | hardcore | for your own mods |
| `logbook` | `{from, days, all, work, hand, drives}` the answer: metres driven in these days, for work, and for work by the player's word only | dashboard | economy |
| `logbook_ask` | `{days}` 1 to 14, asks for `logbook` | economy | dashboard |
| `loot` | `{id, what, value, from}` something that wants a buyer. No `loot_taken` within 1.5 s: sell it yourself | big-jobs, pet | backroom |
| `loot_taken` | `{id}` it has a buyer | backroom | big-jobs, pet |
| `made_good` | `{}` the player paid the damage of an accident, of a parked car, or settled with somebody who was hurt | city-traffic | police-supremacy |
| `mail` | `{from, sender, subject, text, app, path, id, replies, due}` a letter for the app Mail. `app` and `path`: what its button opens. With `from`, `id` and up to three `replies = {{id, text}}` it can be answered: `mail_reply`. `due`: a day for the planner | 35 mods | city-services, phone |
| `mail_reply` | `{from, id, reply}` the player answered a letter that had `replies`; once | phone | 13 mods |
| `marked_person` | `{from, who, name, kind}` this person gets a mark of its own: `hunter`, `target` or `officer`, who has seen the player's gun | bounty, gun-law | enemy-bars, threat-arrows |
| `match_day` | `{name, x, y, from, till, home, away}` once a minute on the day of a match: which stadium, and from which hour to which | match-day | city-rhythm, conversations |
| `match_over` | `{name, x, y, text, mine, just}` a match has ended: the result as a text, `mine`: `won`, `lost` or `drawn` when your club played. `just`: this very hour, else it is only said again | match-day | conversations, news, street-life, taxi, train-driver |
| `may` | `{id, ok, why, help}` the answer to `may_ask`: with `ok = false` the reason and what helps | court, police-supremacy | 11 mods |
| `may_ask` | `{id, from, what, need = {clean, grade, licence, gun, course, vouch}}` may the player do this? `clean`: nothing open and no conviction; `grade`: the heaviest conviction you put up with, 1 to 3; `licence`: a kind of `licence`; `gun`: a class; `course`: an id; `vouch`: how many people. No answer within a second means yes | 11 mods | court, police-supremacy |
| `medicine` | `{cold}` so many hours without a cold | friends, home, hospital, injuries, shops | needs |
| `medicine_plan` | `{from, left, missed, done}` the tablets the player takes home: how many are left, how many were left out; `done`: the box is empty | hospital | injuries |
| `mood_of_area` | `{area, fear, why, till}` how afraid a part of town is after what was in the paper: `fear` 0 to 100, `why` a whole sentence, `till` the day of the game (counted as `stage.lua` counts) on which it is over. At each change and once a minute while it is above 0; 0 means it is over. Every day takes 12 away; an arrest halves it, and after that every day takes 30 | news | street-life |
| `mode_on` | `{from, on, campaign, hour, minute}` a mode with rules of its own runs (every three seconds), or is over (`on = false`): what your mod counts for everyday life, such as hunger or wounds, stands still meanwhile, and a death in it (heard up to ten seconds after the last of these) costs nothing. The clock is lent for that time: `hour` and `minute` are what was yours, and the parts of Better Life read that instead. `campaign`: the long one | outbreak | 15 mods |
| `money_goal` | `{from, text, sum}` something the player could save for | business, home | economy |
| `money_goal_ask` | `{from}` asks for `money_goal` | economy | business, home |
| `my_cars` | `{from, list = {{id, name, model, state, x, y, z, h, area, home}, ...}}` where each car of the player stands, sent when one of them is parked, fetched, lost or bought. `state`: `you` (at the wheel), `parked`, `pickup` (waits to be fetched), `coming` (not ready yet), `auction`, `wreck`, `stolen` or `none`. `x`, `y`, `z`, `h` (radians) and `area` are missing when it stands nowhere; `home`: within 40 m of a home of theirs, where nobody steals it. The homes come from `places` of `Homes`. `marked`: it has a mark on the map already | market | camper, home, inventory, map-markers |
| `my_cars_ask` | `{}` asks for `my_cars` | camper, home, inventory, map-markers | market |
| `name_ask` | `{}` which name did the town hall write down? | licence | city-services |
| `name_set` | `{from, name}` the player has a new name, from the town hall; also the answer to `name_ask` | city-services | licence |
| `news` | `{text, kind, big, area, from, day, hour}` a line for the paper. `kind`: `crime`, `police`, `traffic`, `job`, `sport`, `people`, `weather` or `city` | 43 mods | city-services, economy, home, hospital, news, phone, planner, shops |
| `night_ask` | `{}` who comes along tonight? | home, match-day, night-out | friends |
| `night_friends` | `{list = {{name, model, v, job, likes, here}, ...}}` the answer; `here`: with the player already | friends | home, match-day, night-out |
| `night_on` | `{on, names}` an evening out has begun or is over | night-out | friends |
| `night_over` | `{from, names, good, what, excused, dead, you, hurt}` how it was, for the friends who were there; `excused`: it ended without the player's fault, and nobody holds it against them; `dead`: the name of one who died, `you`: by the player's hand; `hurt`: the name of one the player hit | home, night-out, outdoors | friends |
| `offence` | `{id, from, what, grade, seen, evidence, who, fine, area, day}` something for the police record. `grade` 1 to 3, `evidence` 0 to 100. `fine` alone: nobody has asked for it yet, and Police Supremacy collects it for a matter of grade 1. When your mod asks for the money itself, say so with `due`, what of it is still open (0: all paid), and `paid`. More when it fits: `key`, `photo`, `violent`, `gun`, `masked` (nobody saw the face), `worst` (an officer or several people were killed), `dead` (somebody died of it, whatever `what` says), `own` (the other one began), `settled` (paid already). The same `id` again with a higher `grade`: the charge is worse now | 26 mods | 14 mods |
| `office_ask` | `{}` who needs an office for something? Answer with `office_case` | city-services, shops | business, city-services, court-office, economy, first-week, licence, traffic-law, traffic-stop |
| `office_case` | `{from, id, office, title, text, acts = {{act, text, right, why, danger}}, due}` a matter for a clerk. `office`: `town`, `tax`, `licence`, `police`, `court` or `post`; at most four acts; `due`: a day | business, city-services, court-office, economy, first-week, licence, traffic-law, traffic-stop | city-services, shops |
| `office_case_drop` | `{from, id}` this matter is over | business, city-services, court-office, economy, first-week, licence, traffic-law, traffic-stop | city-services, shops |
| `office_do` | `{from, id, act, clerk, kind}` the player chose this at the counter; `from` is the mod whose matter it is, `kind`: they were friendly. Answer within a second with `office_said` | city-services, shops | business, city-services, court-office, economy, first-week, licence, traffic-law, traffic-stop |
| `office_said` | `{from, id, text, ok, more}` what the clerk says to it; `more`: your mod talks on by itself | business, city-services, court-office, economy, first-week, licence, traffic-law, traffic-stop | city-services, shops |
| `officer_aid` | `{from}` the officer who arrested the player stops the bleeding, so that they live to see the station | city-services | injuries |
| `outbreak_sound` | `{kind, x, y, z, turn}` where a sound of the undead would be heard (`caller`, `horde`). Only sent with `sounds = true` in choices.lua, for a player of sounds that does not exist yet | outbreak | for your own mods |
| `own_arrest` | `{from, level, fine, ride, talk, officer, lent, cuffed, waiting, kneel}` the player gave up; `kneel`: on their knees until the cuffs come; with `cuffed` somebody has put them in cuffs already, with `waiting` the patrol car stands beside them at once instead of driving up; see the table below | police-supremacy, traffic-stop | 12 mods |
| `own_arrest_end` | `{how}` what came of it: `fine` or `prison` | police-supremacy, traffic-stop | city-services, friends |
| `own_arrest_fetch` | `{from}` the player chose the sentence: an officer fetches them from the hall; `own_arrest_state` says `fetched` once it is dark and the cuffs are off | prison | city-services |
| `own_arrest_state` | `{state, ...}` how far it is. At the end `over` with `how` and `text`; `down`: the player was shot down or died on the way; `hurt`: wounded, so officers give first aid until the ambulance is there, and the arrest has to come later | city-services | 13 mods |
| `own_arrest_stop` | `{}` calls it off | police-supremacy, traffic-stop | city-services |
| `paper_shown` | `{from, kind, state, forged, card, name, points}` the player holds out a paper. `kind`: `car`, `gun`, `id`, `passport` or `fishing` | licence | traffic-stop |
| `partner_called` | `{}` | partner | news |
| `passer_call` | `{from, x, y, z}` a passer-by has told the police about shots at this place | city-services | police-supremacy |
| `person_held` | `{who, from, on}` a mod has this passer-by (`tostring(ped)`) in a scene of its own: leave them alone. Said again every 20 s, holds for a minute. `S.claim`, `S.taken` and `S.borrow` of `stage.lua` do it for you | 15 mods | every mod with a scene |
| `person_said` | `{what, voice, mood, who}` somebody on the street answered the player | people-talk | conversations |
| `pet_asked` | `{who}` you let somebody pet your dog | people-talk | pet |
| `pet_called` | `{}` | pet | news |
| `phone_answer` | `{from, id, answer, missed, late}` what the player said to your call | phone | car-trade |
| `phone_call` | `{from, id, name, text, voice, answers = {{id, text, right, why}, ...}, seconds}` rings the player. `voice` is for the mailbox when they do not answer | car-trade, phone | phone |
| `phone_rings` | `{from, id}` it rings | phone | car-trade |
| `photo` | `{what, who, x, y, z, area, mark, near, name}` a picture was taken: what is in the middle of it, and where | photo-mode | big-jobs, channel, news, outdoors, storm |
| `photo_on` | `{}` | photo-mode | court, news |
| `place_find` | `{["for"], kinds, from, to, most, words}` looks for real places; see the table below | 26 mods | map-markers |
| `place_found` | `{["for"], list = {{name, kind, what, x, y, ground, open}, ...}}` the answer | map-markers | 26 mods |
| `places` | `{from, list = {{name, x, y, z}, ...}}` places of yours, up to 24 | 9 mods | 15 mods |
| `places_ask` | `{}` tell your places now | 15 mods | 9 mods |
| `points` | `{points}` points for the licence, from a mod that knows only *Economy* | city-traffic, police-supremacy, traffic-law, traffic-stop | economy, licence |
| `points_gone` | `{points}` so many points are taken away | backroom, friends, traffic-law, traffic-stop | economy, licence |
| `police_arrest` | `{}` the player arrested somebody as an officer | police-duty | news, street-life |
| `police_called` | `{from}` the next star comes from a call and not from a deed on the street: no witness is asked | 11 mods | my-plane, police-supremacy, shops |
| `police_knows` | `{from, who, face, clothes, car, camera, fits, cases}` what the police know about the player, told every five seconds and when it changes: true or false for each; `fits` `{face, clothes, car}`: it matches how they look right now; `cases`: how many matters are being worked on; `shown` false: the player wants to see nothing of it, so show nothing either. They know it without a star, too | police-supremacy | wanted |
| `police_supremacy` | `{}` this part is running | police-supremacy | backroom, economy, hardcore, licence |
| `police_wait` | `{on, level}` the player went down with so many stars and the police still want them; said every two seconds | police-supremacy | hospital |
| `prison_answer` | `{yes}` serves the sentence, or pays | prison | police-supremacy, traffic-stop |
| `prison_offer` | `{from, fine, home, how}` asks the player: prison or the fine? `how` they were taken: `given`, `held`, `shot` or `arrest` | police-supremacy, traffic-stop | bounty, police-supremacy, prison |
| `probe_brakes` | `{worn}` a test asks for brake pads that are so worn, 0 new to 1 gone, on the car you drive | for your own mods | car-care |
| `probe_brakes_set` | `{worn, was}` the answer: how worn they are now, and how worn they were | car-care | for your own mods |
| `pump_here` | `{on, from}` another part serves the pump the player stands at, told again every three seconds: *Car care* keeps its own prompt back | shops | car-care |
| `purchases_answer` | `{how, from, ids}` what the player decided after an older save was loaded: `undo`, `paid` (with the mod and the numbers of its entries) or `later` | 20 mods | 20 mods |
| `purchases_asked` | `{from}` this mod shows the question for all of them | 20 mods | 20 mods |
| `purchases_open` | `{from, who, list = {{id, sum, what}, ...}}` bought (`sum` above 0) or sold after the save that was loaded; `receipts.lua` sends and answers it | 20 mods | 20 mods |
| `race_recording` | `{}` | street-race | news |
| `record` | `{from, who, open, count, warrant, probation, convicted, waiting, court, last = {{id, what, grade, day, area, state}, ...}}` the police record. `state`: `open`, `paid`, `court` or `closed`; `probation`: days left; `who`: `jason`, `lucia` or `you`; `convicted`: `{what, grade, days, violent}` while a conviction counts; `waiting`: what is open without a sum to pay; `court`: the ids that wait for a hearing | court, police-supremacy | 10 mods |
| `record_ask` | `{}` asks for `record` | cases, court, gun-law, prison, status, traffic-stop, wanted | court, police-supremacy |
| `record_carried` | `{from, who}` what `record_carry` brought is in the register now, so the sender can clear its own | police-supremacy | court |
| `record_carry` | `{from, who, list, convictions, probation, reg, decided}` a register that was kept while Police Supremacy was off is handed over. Between the mods of VINCØ | court | police-supremacy |
| `record_set` | `{id, state}`, `{warrant}` or `{probation}` changes it. With `warrant = false`: `arrest` when the player was arrested for it, so unpaid fines are settled too, and `bail` when a bondsman took care of it. `state`: `open`, `court`, `paid` or `closed`. With it, when a fine was asked for: `due`, what of it is still open, and `paid`, what is paid. Without `state`: what came of a talk with a detective, `confessed` (it was said) and `found`, how many percent of evidence more or less | cases, court, crime-scene, economy, police-supremacy, prison, traffic-law, traffic-stop | court, police-supremacy, prison, traffic-law, traffic-stop |
| `register` | `{from, who, entries, worst, convictions, violent, open, probation, clean_days, standing, warrant, dates}` every ten seconds and when it changes. `entries`: `{id, what, level, grade, day, till, area, state, violent, gun}` with `level` `note`, `record` or `conviction` and no `till` when it has no end; `worst`: the grade of the heaviest conviction, 0 for none; `standing` 0 to 100 | court, police-supremacy | backroom, city-services, court, gun-law, home, licence, shops, work |
| `register_ask` | `{}` asks for `register` | city-services, gun-law, home, licence | court, police-supremacy |
| `register_changed` | `{id, what, from, to, why}` an entry came, went or changed its level | court, police-supremacy | 11 mods |
| `register_do` | `{act, id, what, area, why, from}` changes it. `act`: `report` (a meeting on probation was kept), `breach`, `note` (known in this district only), `clear`, `harder` or `appealed` (after an appeal), `session` or `judge` (somebody stands at the counter) | court, prison, traffic-law, traffic-stop | court, police-supremacy |
| `reputation` | `{value}` the name of the player where they are, 0 to 100 | street-life | business, city-traffic, conversations, night-out, planner, police-supremacy |
| `rich_walk` | `{from, sum}` you walk out into the night with that much money, and somebody may have seen it | casino | street-life |
| `riddle_solved` | `{id, title, ending, n, own}` a riddle of Strange Leonida is solved; `n` how many so far, `own`: it was written by a player | riddles | channel |
| `ride` | `{state, name}` the cab for `ride_ask`: `ordered`, `riding`, `done` or `off` | rides | friends, news, night-out |
| `ride_ask` | `{name, x, y, z, who, class}` a cab for the player to this place | casino, city-services, hospital, market, night-out, traffic-stop | rides |
| `ride_for` | `{name, home, place}` the player sent somebody a cab | rides | friends |
| `road_closed` | `{id, from, on, at, reach, text}` the police close a road, and open it again | crime-scene | courier, taxi |
| `road_limit` | `{limit, road}` once a second, in metres a second: from where on it is too fast, and what the sign says | traffic-law | cruise-control, police-supremacy, traffic-stop |
| `rooms` | `{from, part, parts, list = {{id, x, y, z, kind, name}, ...}}` the front doors of the rooms the player can walk into, in parts of 180. An empty list: switched off | shops | map-markers, outbreak |
| `rooms_ask` | `{}` tell the rooms now | map-markers, outbreak | shops |
| `rules` | `{step, parts}` the hardcore rules in force; `step` 0: none | hardcore | economy, firefights, injuries, needs, police-supremacy |
| `rush_hour` | `{from, on}` every 5 s: does the rush hour of City traffic set how many cars drive? Only while `on` is true the cars are its own, and others who thin the traffic stand aside for 15 s | city-traffic | city-rhythm, storm |
| `save_loaded` | `{older, matched, day, from}` another save was loaded, and what the mods keep belongs to it now | for your own mods | 50 mods |
| `search_ask` | `{id}` an officer looks into the player's car. Whoever has something in it that must not be there answers with `search_find` within a second | traffic-stop | courier |
| `search_find` | `{id, from, what, grade}` what they find: `what` in a few words (`hot goods`), `grade` 1 to 3. It becomes an offence | courier | traffic-stop |
| `seize_ask` | `{id, from, sum}` a bailiff wants a car worth about `sum`. Answer with `seized` | economy | market |
| `seized` | `{id, name, sum}` this car is gone for that much; without `name` there is none | market | camper, economy |
| `service_ask` | `{id, from, kind, at, text, stay, park, parked, car, to, lent, police, ask, clear}` asks for a vehicle with somebody: `tow`, `mechanic`, `delivery`, `collector`, `patrol` or `ambulance`; for a place that is closed off `cordon` (two officers), `forensics` or `press`, two people each who take orders. `stay`: how many seconds they work at the place, up to 300, for these three up to 1,200, 900 and 600. `park`: metres before the place where the vehicle stops, 8 to 45. `parked` = `{x, y, z, h}`: it stands there already, for the last three only. A `tow` truck takes a car with it (in testing) with one of these: `ask = true` asks the player what to do (for a phone); `car` (`tostring` of it) and `to`: `garage`, `home`, `pound` (the player's car only), `away`, `{x, y, z, name}`, or `asker`: it is your business once `delivered` is said; `clear = true` takes the broken cars out of the road round `at`. `lent`: you hold the car (`vh.adopt`) and allow it. `police`: when no truck is free, it goes unseen later | 14 mods | city-services, hospital |
| `service_at` | `{id, n, key, ok, ped}` the answer to `service_order`: they stand there in their posture, or did not get there | city-services | crime-scene |
| `service_done` | `{id}` they may leave | 13 mods | city-services |
| `service_order` | `{id, n, to, pose, look, key, fast}` sends number `n` of a crew that is `working` to a place. They turn to `look` and take a posture of `stage.lua`; `key` comes back in the answer | crime-scene | city-services |
| `service_state` | `{id, state, ped, crew, text, hook}` the answer, at once: `none` (nobody is free, do it without) or `coming`, then `near`, `here`, `working`, `gone`. From `near` on `ped` is `tostring` of the person, and `crew` the list of all of them for `cordon`, `forensics` and `press`. For a tow truck that takes a car (`hook` is true) also `asking`, `waiting` (others first, or until nobody looks), `towing` and `delivered`; `clear` answers for each car as well, with `:1`, `:2` behind the id | city-services | 13 mods |
| `shop_help` | `{id, name, job, trust, days}` a friend would stand behind the counter of one of the player's shops. Answered by `shop_helped`; nobody answers within 1.2 s: there is no such shop | friends | business |
| `shop_helped` | `{id, ok, place, why}` the answer: `place` is the shop, `why` the reason for a no | business | friends |
| `sick_note` | `{from, day, till, place}` the player is written off sick, from `day` to `till`, both included. Said again every minute while it lasts | hospital | work |
| `sick_note_ask` | `{}` please say `sick_note` now | work | hospital |
| `slept` | `{from, hours, good, place}` the player slept | camper, home, hospital, needs, outdoors, shops | 9 mods |
| `sofa` | `{from, on, name, x, y, z, till}` a friend lets the player sleep at their place, every ten seconds while it lasts; `till`: the day the friendly nights end | friends | home |
| `stage_begins` | `{from, at}` a vehicle of this mod begins at that place of a road now: nobody else puts one there for 20 seconds | 9 mods | every mod with a scene |
| `stage_people` | `{from, n}` how many people this mod has standing around, so that all mods together stay within a few | 50 mods | every mod with a scene |
| `stock` | `{from, list, uses}` things a mod keeps itself, for the inventory. `list` = `{{id, name, n, about, type, icon, tab, size, stack, hot, main, why, acts}, ...}`, all of them each time; `uses` = `{{hash, word, icon, why}, ...}`: the things of the game it gives an effect when `item_used` comes, `why` when not just now | backroom, injuries, needs | inventory |
| `stock_ask` | `{from}` tell now what you keep and what you know the use of | inventory | backroom, injuries, needs |
| `stock_do` | `{from, id, act}` the player pressed the button of a thing out of `stock`: `from` whose, `act` `main` or one of its `acts` | inventory | injuries |
| `stop_ask` | `{id, from, what, key, why, fine, grade, who, officer, speed, limit, place, search, second, warn}` the police saw something at the wheel: stop the player? `speed` and `limit` in metres a second, `place`: the street, all three for the ticket. `search`, `second` and `warn` say what the register does: the car is always searched, another officer comes along, and the factor for a warning instead of a ticket | police-supremacy, traffic-law | city-traffic, traffic-stop |
| `stop_state` | `{id, state, result, fled}` the answer: `none`, `coming`, `talk` or `over`. `result`: `warning`, `ticket`, `arrest`, `bribed` or `fled`. No answer within a second: do it yourself | traffic-stop | city-jobs, city-traffic, courier, licence, police-supremacy, taxi, traffic-law |
| `storm_ask` | `{from}` what does the sky do? Storm season answers with `storm_state`. Ask it when your mod starts and after a save was loaded | city-rhythm, city-traffic, match-day, work | storm |
| `storm_state` | `{state, name, level}` a storm: `warning`, `on`, `over`, or `calm` under a clear sky (said again every 50 minutes, to whoever asks with `storm_ask`, and after `player_spawned`). Any state may come twice; take a state you do not know as "no storm" | storm | 26 mods |
| `suspect_drop` | `{who}` you give up; see the table below | 10 mods | city-services |
| `suspect_ready` | `{who, from, mine, loose}` a patrol car fetches this person | 11 mods | city-services |
| `suspect_state` | `{who, state, text}` the answer | city-services | 12 mods |
| `talk_choice` | `{who, text, at, to}` see [Talking to people](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#talking-to-people-lines-and-answers-of-your-own) | conversations | for your own mods |
| `talk_fact` | `{name, value, who}` see there | channel, court, gun-law, news, police-supremacy | conversations |
| `talk_lines` | `{from, words, text}` see there | court, gun-law, news, police-supremacy | conversations |
| `talk_open` | `{who, kind, name, mood}` see there | conversations | planner |
| `talk_over` | `{who, how, mood, turns}` see there | conversations | for your own mods |
| `talk_ready` | `{}` Conversations has started: send your `talk_fact` and `talk_lines` again | conversations | channel, match-day, news, storm |
| `talk_say` | `{who, moment}` see there | gun-law, people-talk, pet, street-life | conversations |
| `talk_start` | `{who, moment}` see there | people-talk | conversations |
| `talked` | `{what, mood, first, who, from}` the player said something to somebody. The menu tells it, too | conversations, people-talk | conversations, first-week, people-talk, planner, shops, street-life |
| `taxi_boarded` | `{}` | taxi | news, street-life |
| `taxi_firm` | `{open, drivers}` the player's own taxi firm | taxi | planner, rides |
| `taxi_firm_ask` | `{}` asks for `taxi_firm` | planner, rides | taxi |
| `title` | `{from, title}` the player has earned a title | home, planner | for your own mods |
| `tone` | `{value, from, chosen}` how strict life is, one choice for all mods: `relaxed`, `serious` or `strict`. `chosen` is false until the player picked it | court, police-supremacy | 10 mods |
| `tone_ask` | `{}` asks for `tone` | business, city-careers, city-services, gun-law, police-supremacy, traffic-stop, work | court, police-supremacy |
| `town_meeting` | `{topic, title, yes, mine}` the meeting is over; `mine`: `yes` or `no` when the player spoke or voted | city-services | neighbours |
| `town_rule` | `{id, till, text}` what the town meeting decided, until the day `till`: `fares`, `stalls`, `quiet`, `cars`, `rents`, `patrols` or `tax`. Without `id` nothing holds now | city-services | business, city-rhythm, economy, home, neighbours, police-supremacy |
| `town_rule_ask` | `{}` which rule holds? The answers are `town_rule`, and `town_rule_obey` of everybody who can keep one | business, city-rhythm, city-services, home, neighbours, police-supremacy | business, city-rhythm, city-services, economy, home, neighbours, police-supremacy |
| `town_rule_obey` | `{from, ids}` these rules your mod keeps. The meeting only votes on what somebody keeps | business, city-rhythm, economy, home, neighbours, police-supremacy | city-services |
| `traffic_offence` | `{what}` the player broke a traffic rule, seen or not | traffic-law | 9 mods |
| `train_on` | `{}` | train-driver | news |
| `train_ride` | `{stops, to, metres}` the player rode along as a passenger: how many stops, the name of the last one, and how far | train-driver | for your own mods |
| `treasure_found` | `{id, name, how, n, of}` the find of a treasure map: `how` is `back`, `museum` or `sell` | collector | channel |
| `trip` | `{from, to, metres, seconds, work, car, total}` a drive for the logbook | dashboard | economy, planner |
| `trip_fix` | `{from, id, metres, work, hand, day, t}` that drive was work, or private, after all | dashboard | economy |
| `under_investigation` | `{from, who, ids}` the matters the police still work on, every five seconds: no court and no penalty order for them yet | police-supremacy | court |
| `uninvited` | `{from, harm}` this mod came to the player without being asked: the others wait a while. `harm`: whoever came goes for the player, so no second one of that kind comes for 45 minutes | 37 mods | every mod with a scene |
| `untaxed` | `{amount, what}` money that came or went and is no income, so that nobody taxes it | 39 mods | economy |
| `verdict` | `{from, id, what, result, sum, days, minutes, grade, violent, gun, worst, after, killing}` `result`: `free`, `fine`, `community`, `probation`, `driving_ban`, `course` or `prison`. One matter may bring several of them, one event each. `after`: days of probation once the prison is over; `killing`: somebody died of it | court | 11 mods |
| `volunteered` | `{kind, place, total, day}` you worked for nothing. `kind` is `bank`, `shelter`, `beach` or `church` | city-careers, city-rhythm, shops | for your own mods |
| `vouch` | `{id, list = {{name, from, trust, against}, ...}}` people who speak for the player, `trust` 0 to 100. Below 50 they do not count; `against`: they speak against the player | 11 mods | court, court-office, gun-law, home, licence, police-supremacy, work |
| `vouch_ask` | `{id, ["for"], n}` who vouches for the player? Whoever knows somebody answers with `vouch` and the same `id`, within half a second | court, court-office, gun-law, home, licence, police-supremacy, work | 11 mods |
| `vouch_broken` | `{from, name, why}` somebody vouched for the player at an application, and the player lost that job | work | friends |
| `waiting` | `{from, on, left}` the player waits and the clock runs on fast, about once a second while it lasts, then once with `on = false`. `left`: minutes of the clock still to go. These hours are no sleep, and no time of play either: whoever pays by the hour should not take them for lived | home | business, planner |
| `wanted_hurt` | `{from, level, died}` the player was shot down with so many stars, or died in the hands of the police (`died`). The stars go; whoever wants them may wait until a hospital is done with them | bleeding-out, traffic-stop | bounty, police-supremacy |
| `washed` | `{}` the player had a shower | home, shops | needs, planner |
| `way_back` | `{from, name, x, y, z}` the player was arrested outside a hospital and wants to go back there afterwards, not to the place of the arrest | hospital | city-services |
| `web_ask` | `{}` tell your page now | phone, shops | 13 mods |
| `web_do` | `{from, id, act, dir}` the player pressed something on your page | my-plane, phone, shops | 13 mods |
| `web_site` | `{from, id, name, about, items, pages}` a page of yours in the Browser of the phone, see below | 13 mods | phone, shops |
| `with` | `{from, kind, n, seats, names}` who is with the player: `crew`, `partner`, `friend` or `pet`, and how many seats of a car they need. `fare`: a passenger of the taxi, who is no company; `n = 0` when they are out | crew, friends, night-out, partner, pet, taxi, two-lives | 15 mods |
| `with_ask` | `{}` asks for `with` | 11 mods | crew, friends, night-out, partner, pet, taxi |
| `work` | `{reliability, ranks, contracts}` every ten seconds: how reliable the player is, 0 to 100, their rank in each job, and which contracts they hold (`contracts.guard`, after three watches) | work | economy, gun-law, licence, planner |
| `world_event_done` | `{kind}` an event on the street went well | city-traffic, street-life | news, police-duty |
| `wounds` | `{count, open, bleed, leg, arm, dizzy, sway, kind, at, name, part, zone, side, cause, heavy, inner, severe, broken, passer}` the player's wounds. From `name` on it is the worst one: `zone` is `head`, `neck`, `chest`, `belly`, `upper_arm`, `forearm`, `hand`, `thigh`, `calf` or `foot`, `side` `left` or `right`, `cause` such as `pistol`, `rifle`, `blade` or `fall`, `heavy` an artery, `passer`: a passer-by has tried to stop it already. A wound of an older save has no zone | injuries | 10 mods |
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
| `dialogue_over` `{id, how, choice}` | once at the end. `how`: `done`, `closed`, `timeout`, `gone`, `scene`, `stopped` or `game` (the game wants something of that person). **Only `done` with the right `choice` is a yes** |
| `dialogue_stop` `{id}` | you send it: ends the conversation |

[examples/small-mission](https://github.com/BattleOnTheRock/VINCO/blob/main/examples/small-mission/README.md) is a whole small job built on it. To play conversations without Better Life, copy `dialogue.lua` out of the part's folder into your mod; its head says how.

## Errors, limits and giving back

**An error ends the mod**, wherever it happened, and only this one. All others go on. The player gets a short message, the page and the log name file, line and the way there. After that nothing of the mod runs until it is loaded again;
what still calls a function that reaches the game gets the error *this mod is off*. `pcall` catches errors you expect.

| Limit | |
|---|---|
| memory of a mod | 64 MiB |
| work in one call | 50 million steps of Lua, then the mod is *stopped: too much work in one go*. Long before that the game stutters |
| pages, rows of a page, texts of a choice | 200, 2,000, 2,000 |
| timers and waiting functions | 1,000 |
| listeners | 8,192 |
| vehicles, people and things a mod made that are still in the world | 1,024, then making one more answers `nil, "full"` |
| events in one tick | 1,024 for all mods, the rest is dropped |
| value of an event | 32 KiB as JSON |
| value in the store, the whole store | 2 MiB, 4 MiB |
| tables inside tables (store, events, JSON) | 64 deep |
| prompts, lines of jobs | 16, 24 |

When the mod is loaded while another program holds one of its files, it waits for the file and starts by itself. A `store.json` that cannot be read is kept as `store.json.bad`, and the mod starts with an empty store.

### Giving back

When a mod ends, its pages, keys, timers, markers, meters, panels, phone apps and screens go by themselves. **What you did to the game stays**: cars, people, weapons, clothes, settings of the game, a frozen car. Put that back in `vh.on_stop`:

```lua
local car, frozen

vh.on_stop(function()
  if frozen then vh.native("ENTITY::FREEZE_ENTITY_POSITION", vh.native("PLAYER::PLAYER_PED_ID"), false) end
  if car then vh.release(car) end      -- deleted when nobody looks
end)
```

It also runs when the player loads another save and the store of your mod is another one there (see [Files, JSON, storage](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-api.md#files-json-storage)): your mod then starts again at once.

**Why it ends** is the function's argument (in testing; a function that takes none runs as before):

| `why` | |
|---|---|
| `"off"` | the player switched your mod off |
| `"reload"` | it is loaded again: by the row that loads all mods again, or switched on while it ran |
| `"load"` | a save was loaded, and your mod goes on with the store of that save |
| `"undo"` | the player took a load back (*Back to the mods' data before the last load*) |
| `"fresh"` | a new game: the stores are emptied |
| `"needs"` | a mod yours needs is gone, or one it cannot run beside came |
| `"error"` | it was stopped by an error |

With `"load"`, `"undo"` and `"fresh"` the game is already in the other state: **what you write into your store in there is not kept**, and money you pay in there lands in the save the player is in now, not in the one your mod knew. Pay nothing back then, and do not book what was open: the store of the other state has its own. When the game itself closes, `vh.on_stop` does not run at all.

In a bundle (`vh.bundle`) a part hears `"off"` when it alone is switched off, `"error"` when its errors stopped it, and else what the whole mod was told.

It runs once, also after an error, and may still call everything but should be short. Several are allowed; when one fails, the others still run.

Be kind to the player's save: no wanted level, no death and no move to another place without a question, nothing during missions (`vh.mission()`), and money only for something the player did.

## Versions of the interface

`vh.api()` answers a text of two numbers, now `"1.1"`; `api = 1.1` in the manifest keeps your mod off where it could not work. What is new in which version stands in [lua-changes.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/lua-changes.md).

- **The second number grows** when something is added: a function, a field, an event, an answer behind the others. A mod written for 1.1 runs with every later 1.x.
- **What stays the same within 1.x:** names, the order and kinds of arguments, the kinds of answers, the fields of events, names of permissions, lines of the manifest. A limit may become wider, never narrower. A function may leave a group for a smaller one that belongs to it, so what your manifest names is still enough.
- **What may change at any time:** the words of messages and errors, how things look, the order of events within a tick, what functions of the game do after an update of the game, and everything marked *in testing*.
- **Before something goes** it stands in the list of changes as *going* for at least two versions of VINCØ, still works, and writes one line into the log of the mod that uses it.
- **The first number grows** when something was taken away. A mod with `api = 1.x` then stays off and says so.

For a single function `vh.has("settings")` is the shorter way: it also works in VINCØ 1.0, which has no `vh.api` yet.

## Testing a mod

A `test.lua` beside `main.lua` presses the rows of your mod and looks at what it does, without the game and in a second. How to write and run it: [mod-tests.md](https://github.com/BattleOnTheRock/VINCO/blob/main/docs/mod-tests.md). `tools/pack-mod.ps1` looks through the mod, runs the test and packs it into a zip for others.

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
