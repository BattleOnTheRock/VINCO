# Lua mods

VINCØ loads Lua mods from `mods\scripts` (one folder each, `main.lua` + `manifest.ini`). The release brings these built-in mods, all **off** until you switch them on in *MODS › Built-in*; all are in testing.

| Mod | Folder | What it does | Spec |
|---|---|---|---|
| Bounty | `bounty` | Nothing to switch: get wanted, keep the police on your tail for at least 20 s, then lose them. | – |
| Courier jobs | `courier` | Set a waypoint on the map at least 200 m away, then the mod's page > Take a parcel to my waypoint. | – |
| Cruise control | `cruise-control` | In a car, numpad 9 (menu closed) holds your speed. Numpad + and - change it by 10 (kph or mph, as the menu's units). | – |
| Hardcore | `hardcore` | Pick a level on the mod's page: Realistic or Hardcore. Custom keeps your own choice of the parts below. | – |
| Buy a home | `houses` | Four homes are for sale, marked green on the map: from the Starlet Motel ($2,500) to the Y Hotel ($14,000). | – |
| Map markers | `map-markers` | Drop your own markers on the map: the mod's page > Mark this spot. Up to 20, kept between sessions. | – |
| Partner | `partner` | A companion of your own. Numpad 0 calls them to you, or sends them home. | – |
| Pet dog | `pet` | Your own dog: the mod's page > Call my dog. Eight breeds; a new breed counts from the next call. | – |
| Photo mode | `photo-mode` | Press Home (or the key on the mod's page): the world stops, everything VINCO draws goes and the free camera starts. | – |
| Police duty | `police-duty` | Wear a uniform first if you like: ME > Look > Uniforms. Then the mod's page > On duty. | – |
| Route arrows | `route-arrows` | Set a waypoint on the map: glowing 3D arrows show the game's GPS route on the road ahead, the next turn brighter. | [`mods.route-arrows`](Feature-specifications#modsroute-arrows) |
| Sandbox guns | `sandbox-guns` | Pick a gun on the mod's page (MODS > Built-in > Sandbox guns > OPEN). Experimental: switch the mod off if anything misbehaves. | – |
| Sleep | `sleep` | Sleep anywhere, even in your car: numpad 7 (menu closed) or the mod's page > Sleep now. | – |
| Speed records | `speed-records` | Just drive: the mod keeps your top speed, your 0-100 kph (or 0-60 mph) time and your longest jump, overall and per vehicle. | – |
| Street race | `street-race` | Make a track: "Record a new track" on the mod's page, then drive it. A checkpoint is set every 120 m and in sharp bends. | – |
| Taxi fares | `taxi` | Get into any car, then the mod's page > Ask for a fare. A passenger waits about 30 m away (yellow marker). | – |
| Threat arrows | `threat-arrows` | Arrows at the edge of the screen point to people who fight you and are out of sight, with their distance. | – |
| Train driver | `train-driver` | Get on a train, or use "Take me to the nearest train" on the mod's page (a train must be within 120 m). | – |
| World events | `world-events` | Now and then something happens near you, with people already in the street. The person is marked on the map, the task shows at the top. You have 90 seconds. | – |

# Lua API reference


ViceMenu (0.9.0 and newer) runs Lua mods. Each mod is a folder `scripts\<mod>\` beside `ViceMenu.asi`, with a
`main.lua` and an optional `manifest.ini`. To start one, use the template repo
[vicehook-lua-template](https://github.com/0x000NULL/vicehook-lua-template) (its README has the steps), or copy `template-lua/` from ViceHook's repo. For a complete mod, see `examples/garage/` in
[ViceHook's repo](https://github.com/0x000NULL/vicehook/tree/main/examples/garage).

- **Lua:** Lua 5.4.7, built into ViceMenu.asi. There is nothing else to install.
  - Lua 5.4 rather than LuaJIT: model keys and entity references are 64-bit, and Lua 5.4 has 64-bit integers. LuaJIT
    numbers are doubles, which cannot hold every 64-bit key.
  - Lua 5.4 also builds from its C source with the project's own compiler, and speed is not what a menu mod needs.
- **When mods load:**
  - At start, ViceMenu loads every `scripts\<mod>\main.lua`, in folder-name order.
  - **ViceMenu > Lua mods > Reload Lua mods** closes every mod and loads them all again, with no game restart. Its
    hotkey is set like any other: the hotkey key on the item.
- **What a mod is given:**
  - Each mod runs in its own Lua state.
  - `main.lua` runs once, at load. It sets up pages, hotkeys and frame functions, and those run later.
- **Errors:** an error turns off that mod alone.
  - Its pages leave the menu, and its hotkeys and frame functions stop.
  - `ViceHook.log` gets the message with its file and line (`garage/main.lua:12: ...`) and a traceback. The player
    sees the first line.
  - **ViceMenu > Lua mods** shows the mod as off, with the reason.
- **Limits:**
  - Each call into a mod may run 50 million Lua instructions. Past that it is stopped as an endless loop, and the mod is
    turned off.
  - A mod may use 64 MB of memory.
  - A mod may have 100 pages, and a page 2,000 items.

## The sandbox

A mod has: the base functions, `string`, `table`, `math`, `utf8`, `coroutine`, and `os.time`, `os.clock`, `os.date`
and `os.difftime`.

It does not have:

- `io`, the rest of `os` (`os.execute`, `os.remove`, `os.getenv`...), `package`, `require`, `debug`, `dofile` or
  `loadfile`;
- `load` with Lua bytecode. A text chunk loads; bytecode can break a sandbox.

Files are only reached through `vh.read_file` and `vh.write_file`, and only in the mod's own folder.

`print(...)` writes to `ViceHook.log`, as `vh.log` does.

## manifest.ini

```ini
id = garage            # the folder it installs to (tools/package.ps1); letters, digits, - and _
name = Garage          # shown in ViceMenu > Lua mods; default: the folder name
version = 1.0.0
author = Your name
min_vicehook = 0.9.0   # an older ViceHook does not run the mod, and says why
default = off          # VINCO: the mod stays off until the player switches it on (built-in mods use this)
permissions = natives, spawn   # VINCO 0.8.5: what the mod may use (see Permissions); without the line: everything
```

**Permissions (VINCO 0.8.5):** a mod says in `manifest.ini` what it needs. Without a `permissions` line it may use
every function, as before, and the log says so once. With the line it may use only what it lists; any other call of
the list below fails with an error that names the line to add (`vh.cash_add needs "permissions = cash" in this mod's
manifest.ini`). `permissions = none` asks for nothing beyond the menu, timers, events, markers, the HUD and `vh.store`.
Unknown names are logged and left out. The player sees each mod's permissions in *MODS › Lua scripts › Script manager*.

| Permission | Opens |
|---|---|
| `natives` | `vh.native` – any game function; `vh.throw` |
| `spawn` | `vh.spawn_vehicle`, `vh.spawn_ped`, `vh.spawn_object`, `vh.give_weapon`, `vh.add_part`, `vh.remove_part` |
| `cash` | `vh.cash_add`, `vh.cash_take` |
| `files` | `vh.read_file`, `vh.write_file` (own folder only; `vh.store` always works) |
| `menu` | `vh.row` – switches and runs rows of the menu (never risky or confirmed rows); since 2026-12-20 |

**Script manager, live reload and debugging (VINCO 0.8.5):** *MODS › Lua scripts › Script manager* shows one mod at a
time: version, author, folder, state, memory, the ViceHook it needs and its permissions. *Reload this mod* loads only
that mod fresh from its files. *Copy its error with the trace* copies the last error with the Lua stack trace (file and
line of every call); *Copy its log* copies its last 20 `vh.log` lines and errors. *Live reload* (off by default) looks
once a second at the dates of each running mod's `main.lua` and `manifest.ini` and reloads a mod when you save it in
your editor. The full list of functions, generated from the source, is the wiki page *Lua API index*.

**Switching mods on and off (VINCO):** MODS › Built-in (and MODS › Lua scripts) has a switch per mod. It works at once, with no restart: off
closes the mod (its pages, hotkeys, timers and map markers go), on loads it fresh. The choice is kept in
`ViceMenu_LuaMods.ini` beside ViceMenu.asi (`folder=on` / `folder=off`). A mod not listed there runs, unless its
manifest says `default = off`. The files a mod saved in its folder stay either way.

**Built-in mods (VINCO), in testing:** the release brings nineteen mods in `scripts\`, all off until you switch them on. All of them are in testing: the interfaces they use are not confirmed in game yet.

| Mod | What it does |
|---|---|
| `partner` | A companion who follows you, waits, attacks or holds at gunpoint the person you last aimed at; an emergency call that sends two officers; self-defence (up to two stars are cleared after you were attacked); saved vehicle spots that come back. Numpad keys 0-4, 6, 8. Needs SETTINGS › Labs › experimental spawning. VINCØ, MIT. Untested in game. |
| `map-markers` | Drop up to 20 markers on the map where you stand, kept between sessions; your car gets a marker when you get out. ViceHook 0.16.0's example, MIT, unchanged. |
| `sleep` | Sleep 2 to 12 hours anywhere, also in the car: the screen goes dark, the clock moves on, you wake up with full health. Not while wanted. Numpad 7. VINCØ, MIT. Untested in game. |
| `pet` | A dog of your own (eight breeds, a name of its choosing): heel, sit and stay, get the person you aimed at, rides along in your car, comes back when lost, and with *Bring my dog along* after a load too. Numpad 5 = stay / come. Needs experimental spawning. VINCØ, MIT; ideas from GTA V's Pets V, DogDog, MyDog. Untested in game. |
| `courier` | Take a parcel to your map waypoint (at least 200 m away) in time: $100 plus $1 per 10 m, at most $2,000; the customer steps out near the drop. Needs experimental spawning for the customer. Flow after VISE's `delivery_flow_demo` (MIT). Untested in game. |
| `bounty` | Lose the police after a chase of at least 20 s: $250 for each star; nothing after dying or an arrest. Rules from Kerosene's "Bounties" example (MIT). Untested in game. |
| `houses` | Five homes for sale ($2,500 to $19,500, at the game's own teleport spots): buy with your wallet's cash, rest there (8 hours, full health), go home from anywhere, sell back for half (at most $5,000). Ideas from GTA V's The Savehouse Mod and SH-Mod. Untested in game. |
| `police-duty` | On duty, the radio sends you after a suspect 45-70 m away (marked red): aim at them or catch them on foot and they put their hands up; walk up to cuff them. Some are armed and fight. $300-$800 an arrest. Needs experimental spawning. VINCØ, MIT. Untested in game. |
| `taxi` | Ask for a fare in any car: a passenger waits 30 m away, gets in when you stop next to them, and names one of 14 places; $50 plus $1 per 20 m (at most $1,500) and a quarter more on time. Needs experimental spawning. VINCØ, MIT; flow after VISE's `delivery_flow_demo`. Untested in game. |
| `speed-records` | Your best top speed, 0-100 km/h time and longest jump, overall and per vehicle model; a note when you beat one. Read-only. VINCØ, MIT; idea after VISE's `speed_trap`. Untested in game. |
| `route-arrows` | Since 2026-12-20. With a waypoint set: the game's GPS route as glowing 3D arrows on the road ahead (chevrons or arrows, flat on the road or floating, three sizes), the next turn bigger and brighter; the whole way or only near turns, 80 / 140 / 200 m ahead, on foot too if you like. Off, it costs nothing. VINCØ, MIT. Untested in game. |
| `cruise-control` | Numpad 9 holds your speed; S or Space, leaving the car or a crash turns it off; numpad + / - change it by 10 km/h; a speed limiter. After VISE's `vehicle_cruise_control.luau` (MIT). Untested in game. |
| `sandbox-guns` | Since 2026-12-20, experimental. Ragdoll gun (people you shoot fall over), freeze gun (what you shoot stops; shoot again to let go) and gravity gun (numpad . grabs what you aim at, numpad . again throws it where you look). Uses `vh.aimed_entity` and `vh.throw`, so it never touches you, your car, the other character or your bodyguards. A mod rather than a menu row, so it can be switched off if it misbehaves. VINCØ, MIT; idea after Riptide's sandbox guns (MIT). Untested in game. |
| `threat-arrows` | Since 2026-12-20. Arrows at the edge of the screen point to people fighting you outside your view, with their distance; the game's own combat state decides (`PED::IS_PED_IN_COMBAT`), the people come from `vh.nearby_people` every 400 ms. VINCØ, MIT; idea after Riptide's off-screen threat arrows (MIT). Untested in game. |
| `photo-mode` | Since 2026-12-20. Home (or Page Down / End, on its page) stops the world (game speed 0, in testing; "Slow" x0.25 is the fallback), freezes the clock, starts the free camera and turns on *Clean recording mode*; Page Down steps through the screen filters; the same key puts every row back as it was. It runs the menu's own rows through `vh.row` (`permissions = natives, menu`). VINCØ, MIT. Untested in game. |
| `train-driver` | Since 2026-12-20. On a train: Page Up / Page Down set its speed (eased, at most 45 m/s), End sounds the whistle; stop at stations or run through, leave the station now, an indestructible train. "Take me to the nearest train" (within 120 m) and "Look for trains around me" (writes what it finds to the log: whether trains run in this build is not confirmed yet). The trains are the eight models the catalogue files as trains; `vh.nearby_vehicles` finds them. VINCØ, MIT. Untested in game. |
| `street-race` | Since 2026-12-20. Record a track by driving it (a checkpoint every 120 m and in sharp bends, up to 100), then race it: stop at the start, a 3 s countdown, glowing 3D arrows (`vh.draw_arrow3d`) and a map marker show the next checkpoint, the timer shows how far ahead or behind your best you are. Best time and splits per track, laps on a track that ends near its start, up to 20 tracks. Nothing is spawned. VINCØ, MIT. Untested in game. |
| `world-events` | Since 2026-12-20. Every 1 to 7 minutes (Rare / Normal / Often) something happens near you with people who are already in the street: a purse snatcher runs (catch them on foot), a car breaks down (stand by it for 5 s), two people fight (aim at one to break it up), a driver gets out and comes at you, a mugger walks up (aim at them, or they take $100), a hitchhiker waits (stop next to them, drive 400 m), a car thief races off (stop the car), someone lost a wallet (find it at the marker, bring it back). 90 s per event, a marker and a line at the top; $50 to $400 through the game's own pay-in for helping; each kind can be switched off. Never while you are wanted. Bigger events (an arena, camping) follow. VINCØ, MIT. Untested in game. |
| `hardcore` | Since 2026-12-20. The realism and difficulty wishes in one mod, each part its own switch, the levels Realistic and Hardcore set them all: health regeneration slow or off, more damage taken (x1.5 / x2, in Lua), limping below 35 % health, 20 s or 10 s of breath under water, headshots kill (people around you, in testing), shot cars stall instead of exploding, a hospital bill after dying, a seatbelt (Delete in a car; config flag 32, in testing), police that remember the car you fled in for 30 minutes (a star when an officer sees you in it; other parts clear it), speeding fines past police. Off puts the game's values back. VINCØ, MIT. Untested in game. |

## Values

| Lua | What it is |
|---|---|
| entity | A ped, vehicle or object, as natives return it. Compare entities with `==`. `tostring` shows one. There is no "none" entity: natives return `nil`, and `nil` passes "none". |
| vector | A table `{x = , y = , z = }`. Numbers, in metres. |
| model key | An integer: the game's 64-bit model key, as `vh.model_key` returns it and the spawn lists use. Keys above 2^63 are negative in Lua. Write them with `string.format("0x%X", key)` and read them back with `math.tointeger(tonumber(text))`. |
| angles | Headings and rotations are in radians, as the game uses them. |

## Natives

### `vh.native(name, ...) -> result`

Calls a game native by its name in ViceHook's `natives.h`, as `NAMESPACE::NAME`. For example:

```lua
local me = vh.native("PLAYER::PLAYER_PED_ID")
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
vh.native("ENTITY::SET_ENTITY_HEADING", me, 1.57)
```

- **Natives a mod can call:** only the 6,829 natives in natives.h. A name that is not there is an error. The list,
  with each native's types, is `tools/natives.lua` in the template.
- **Argument types:**
  - `Entity` takes an entity or nil;
  - `Vector3` takes a vector;
  - `float` takes a number;
  - `int` and `Hash` take an integer;
  - `BOOL` takes a boolean, or an integer where 0 is false;
  - `Any` takes an integer (a raw 64-bit cell) or a boolean.
- **Argument count:** it must be exact.
- **Results:**
  - an entity, or nil for none;
  - a vector;
  - a number;
  - an integer: `int`, an unsigned 32-bit `Hash`, or the raw cell for `Any`;
  - a boolean;
  - nothing for `void`.
- **When it is an error:** when the running game has no handler for the native.
- **Pointer arguments:** natives that take a pointer, typed `Any`, cannot be given one from Lua. Use the functions
  below where they exist.

How much each native was checked is in natives.h, on the comment above it: verified in game, inferred, or a guide
name. Natives that crash the game crash it from Lua too.

## Menu

### `vh.page(title) -> page`

A new page. The mod's first page is linked from **ViceMenu > Lua mods**, and its other pages are reached through links.
Item labels are shown as they are.

| Method | What it adds or does |
|---|---|
| `page:action(label, fn)` | An item. Enter runs `fn()`. A hotkey can be set on it, by the item's name `<mod name>: <label>`. |
| `page:toggle(label, on, fn)` | An ON/OFF item that starts at `on`. Each change calls `fn(on)`; `fn` may be nil. It can have a hotkey, like an action. |
| `page:choice(label, options, index, fn)` | An item with options (`{"Low", "High"}`) that starts at `index` (from 1). Left and Right change it and call `fn(index)`. |
| `page:slider(label, min, max, step, value, fn, unit)` | A value from `min` to `max` in steps of `step` (at most 201 steps), starting at `value`; Left and Right move it and call `fn(value)` with the number. `unit` (optional) is shown after it, e.g. `"%"` or `"m"`. Since 0.8.1. |
| `page:section(title)` | A heading that groups the items below it; the cursor skips it. Since 0.8.1. |
| `page:link(label, other)` | Opens another page of this mod. |
| `page:info(text)` | A line to read. Enter does nothing. |
| `page:clear()` | Removes every item, to build the page again. |
| `page:title(text)` | Gives the page a new title. |
| `page:open()` | Shows the page. It opens the menu if it is closed. |

The menu shows changes from the next frame. Toggles, choices and sliders are the menu's own switches and value rows
(since 0.8.1), so they work with the mouse, Enter and Left / Right like every other row. A mod for older menus can check
`if page.slider then ... end` before it uses the new items.

### `vh.back()`

Goes back one page, as Backspace does.

### `vh.ask_text(title, start, fn)`

Shows ViceMenu's name page with `title`, and with `start` already typed. When the player picks Save, `fn(text)` gets
what they typed.

- The name page takes letters, digits, space, `-` and `_` (Shift gives capitals), up to 40 characters.
- Backing out calls nothing.

## Hotkeys and frames

### `vh.hotkey(key, fn)`

Runs `fn()` when `key` is pressed while the menu is closed.

- `key` is a name as in ViceMenu.ini: `F11`, `K`, `5`, `NUMPAD7`, `HOME`, `PAGEUP`, `MULTIPLY`, and so on. F1 to
  F3 and F7 to F9 are taken by VIctory, F5 to F10 by VODKA and larp (F10 is their settings menu; VODKA also uses Alt+Enter, `[` and `]`, and U/O with 7 to 0), F11 by the Garage
  mod, F12 by both templates, F4 and B (the second open key, by default) open ViceMenu and Insert reloads plugins. Free: `PAGEUP`, `PAGEDOWN`, or `F13` to
  `F24` on a keyboard that has them.
- An unknown name is an error.
- ViceMenu's own keys and hotkeys come first.
- `fn = nil` removes the key.

### `vh.on_frame(fn)`

Calls `fn()` every frame, after the menu's input. Keep it short. For work that need not run each frame, check
`vh.ticks()` and return early.

## Messages and time

| Function | What it does |
|---|---|
| `vh.notify(text)` | Shows `text` in the corner of the screen, and writes it to ViceHook.log. |
| `vh.log(...)` | Writes a line to ViceHook.log: `ViceMenu: Lua <folder>: ...`. |
| `vh.ticks() -> ms` | Milliseconds since Windows started (an integer). |
| `vh.version() -> "0.9.0"` | ViceHook's version. |
| `vh.mod` | The mod's manifest: `vh.mod.folder`, `.name`, `.version`, `.author`. |

## Files

| Function | What it does |
|---|---|
| `vh.read_file(name) -> text or nil` | The file's text, or nil when it isn't there. |
| `vh.write_file(name, text)` | Writes the file, replacing it. |

- **Allowed names:** `name` must be a plain file name in the mod's folder: letters, digits, `-`, `_` and `.`. No
  folders, no `..`, no leading or trailing dot, and no Windows device names (`CON`, `NUL`...). Any other name is an
  error.
- **Size:** up to 4 MB.
- **How it writes:** to a temp file, then renamed over the old one. A crash midway leaves the old file.
- **Installing a newer version** of the mod replaces its own files and keeps the files it saved.

## Spawning and models

| Function | What it does |
|---|---|
| `vh.spawn_vehicle(model, at, heading) -> entity or nil` | Creates a vehicle at vector `at`, facing `heading` (radians). It waits a few frames for the game. |
| `vh.spawn_ped(model, at, heading) -> entity or nil` | The same for a ped. |
| `vh.spawn_object(model, at) -> entity or nil` | The same for an object. |
| `vh.model_key(entity) -> key` | The entity's 64-bit model key. natives.h types `GET_ENTITY_MODEL` as a 32-bit Hash; this gives the whole key. |
| `vh.model_name(key) -> name, kind` | The name in ViceMenu's spawn lists and `"vehicle"`, `"ped"` or `"object"`. nil when the key is in no list. |
| `vh.find_model(name) -> key, kind` | The reverse: a spawn-list name such as `"banshee"` to its key. |

The spawn functions return nil when the game refused the model. ViceHook.log says why.

## Vehicle parts

Every look in this game is a part: the paint, window tint, neon, rims, liveries and body parts, and the performance
parts too. Each part is a 32-bit id from the game's part catalogue, and each sits in a slot.

| Function | What it does |
|---|---|
| `vh.vehicle_parts(vehicle) -> {id, ...}, full` | The parts the vehicle has now, read from the game. That covers the parts it came with, the ones bought in the game's shops and the ones added since. `full` is true for a list read from the game. It is false, with only the parts set through ViceMenu, when ViceHook can't read this game build's list. |
| `vh.add_part(vehicle, id) -> ok` | Puts a part on, replacing the part in its slot. `ok` is false when `id` is not a part of the game. |
| `vh.remove_part(vehicle, id) -> ok` | Takes a part off. `ok` is false only for an id of 0 or no vehicle. |
| `vh.session() -> n` | A number for this run of the game. It stays the same through "Reload Lua mods" and changes when the game starts again. Use it to do something once per run. |

- **Presets:** some looks are presets that stand for several parts. The paints, window tints and neon kits from
  ViceMenu's Looks page are presets. Adding one puts on the parts it stands for, and the list shows those parts, not
  the preset's id.
- **Copying a vehicle exactly:** `vh.add_part` takes every id in the list, the parts of presets included. To make a
  new vehicle of the same model match a list, take off the parts the list doesn't have with `vh.remove_part`, then add
  the list. A freshly spawned vehicle starts with its model's own parts, and its paint may be random. Garage
  ([examples/garage](https://github.com/0x000NULL/vicehook/tree/main/examples/garage) in ViceHook's repo) does exactly this.
- **Timing:** a part added shows a frame later. `vh.vehicle_parts` already lists it.
- **How it works:** [docs/research/vehicle-parts.md](https://github.com/0x000NULL/vicehook/blob/main/docs/research/vehicle-parts.md).

## From ViceHook 0.12-0.16: timers, events, JSON, storage, map markers

Since VINCO 0.4.2 (2026-12-18). Ported from ViceHook 0.16.0's `menu/luahost.cpp` (MIT) with the same names and rules,
so mods written for them run here. `vh.version()` says `0.12.0`, so a mod with `min_vicehook = 0.12.0` loads. Not
there (yet): `vh.draw`, `vh.pad`, `vh.mouse`, phone apps, the story flow, `vh.mem_read`, animations.
Use `vh.has("draw.rect")` to ask before you call something.

| Function | What it does |
|---|---|
| `vh.after(ms, fn) -> id` | Runs `fn` once, `ms` milliseconds from now. |
| `vh.every(ms, fn) -> id` | Runs `fn` every `ms` milliseconds (more than 0). |
| `vh.cancel(id) -> bool`, `vh.cancel_all() -> n` | Stops one timer, or all of the mod's. |
| `vh.wait(ms)` | Only inside a function `vh.after` or `vh.every` runs: goes on `ms` later, the rest of the game running meanwhile. |
| `vh.game_time() -> ms` | The game's own timer (GET_GAME_TIMER). |
| `vh.on(name, fn) -> id`, `vh.off(id)` | Calls `fn(name, value)` for each event of that name (`"*"`: every event), at the start of the next frame. |
| `vh.emit(name, value) -> true` | Sends an event to every Lua mod (there is no plugin bus in VINCO). The value goes as JSON, at most 32 KiB. |
| `vh.json.encode(value) -> text`, `vh.json.decode(text) -> value` or `nil, why` | JSON, as in ViceHook. |
| `vh.store.get(key, default)`, `.set(key, value)`, `.delete(key)`, `.keys()`, `.clear()` | Values kept in the mod's `store.json` (at most 4 MB, written through a temp file). A broken file is kept as `store.json.bad` and the store starts empty. |
| `vh.joaat(text) -> hash` | The game's name hash (lower-cased first). |
| `vh.give_weapon(ped, weapon) -> ok` | A weapon by name (`"weapon_pistol"`, joaat'd) or hash, given the way ARSENAL › Give Weapon does it. |
| `vh.marker_add(pos, style) -> id or nil` | A marker on the map and minimap. `style`: `"waypoint"` (default), `"friendly"`, `"objective"`, `"safehouse"`, or a style hash. |
| `vh.marker_add_for(entity, style) -> id or nil` | One that follows an entity (moved every frame). |
| `vh.marker_move(id, pos)`, `vh.marker_remove(id)`, `vh.marker_name(id, label)` | Move, remove, or name one of the mod's own markers. A mod's markers go when it reloads or is switched off. |
| `vh.marker_sprite(id, sprite)`, `vh.marker_colour(id, colour)`, `vh.marker_scale(id, scale)` | Since 2026-12-19, as ViceHook 0.18.0's. A marker's icon (a sprite hash, or its name such as `"BLIP_BANK"`), its colour (`"red"`, `"green"`, `"light_blue"`, `"yellow"`, `"gold"`, `"orange"`, `"purple"`, `"pink"`, `"white"`, `"grey"`, a blip modifier hash, or `nil` for the style's own) and its size (above 0, up to 10). `false` for a marker that isn't the mod's own. |
| `vh.has(path) -> bool` | That function or table is there (`"store.keys"`). |
| `vh.units() -> string` | Since 2026-12-20. `"metric"` or `"imperial"`: the units the menu shows (*Widget units*, by default like the game, which says miles). Mods show speeds and distances in them. |
| `vh.speedometer_cruise() -> bool` | Since 2026-12-19. The menu's speedometer handles cruise control (NUM 9, NUM + / NUM -; *VEHICLE › Handling › Cruise control keys*). The built-in mod Cruise control then stands aside. |
| `vh.gps_route([ahead [, step]]) -> table or nil` | Since 2026-12-20. The player's GPS route ahead (default 120 m, at most 500; a point every `step` m, default 8): a list of `{x, y, z, h, d, turn}` with the point on the ground, the road's heading there (degrees as the game counts them: 0 north, growing to the left), the metres along the route from you, and `turn` (the navigation's turn kind) where the route turns. The points stay in place along the road while you drive. `nil` without a waypoint or route, and while the menu, the pause menu or a shop is open. Asking for it keeps the route read even with the navigation banner off. |
| `vh.world_to_screen(x, y, z) -> sx, sy or nil` | Since 2026-12-20. Where a world point is on the screen, 0..1 from the top left (the game's `GET_SCREEN_COORD_FROM_WORLD_COORD`); `nil` behind the camera or off the screen. |
| `vh.draw_arrow(x, y, size, angle [, opacity])`, `vh.draw_rect(x, y, w, h, rgba)`, `vh.draw_text(text, x, y, size, rgba [, align])` | Since 2026-12-20. Shapes on the screen for this frame, in screen fractions (`size` and text size: a fraction of the screen height; `angle`: degrees clockwise from straight up; `rgba`: `0xRRGGBBAA`; `align` 0 left, 1 centre, 2 right). Call them from `vh.on_frame` every frame: the list starts empty before each round. Never drawn over the menu, the pause menu or a shop; at most 400 shapes a frame. |
| `vh.draw_arrow3d(x, y, z, heading [, opts])` | Since 2026-12-20. A solid 3D arrow lying on the road at that world point, drawn by the menu in perspective for this frame (top face, lit side walls, a glow and a shadow on the road; at most 40 a frame; left out where the player's own car is in front of it). `opts`: `size` (1 = about 3 m), `opacity`, `pitch` (degrees, up the slope), `turn` (bigger, brighter, pulsing), `style` (`"chevron"` or `"arrow"`), `hover` (raised and tilted towards the camera), `light` (the game's own light on the road under it, in testing), `height` (the body's thickness, 1 = 7 cm flat per size 1, up to 4; since 0.8.1), `lead` (0 to 2 frames of camera lead against overlay latency; since 0.8.1, in testing). Needs the `ViceHook.dll` of 2026-12-20 or later for the bodies; with an older one flat arrows stand in. |
| `vh.aimed_entity([within_ms]) -> entity or nil` | Since 2026-12-20. The person, vehicle or object the player aims at now (free aim), never the player. With `within_ms` (up to 60000) also the last one aimed at that long ago, if it still exists. |
| `vh.nearby_people([radius [, max]]) -> {entity, ...}` | Since 2026-12-20. The living people around the player, nearest first: never the player, the other story character or a player ped. `radius` above 0 up to 120 m (default 60), `max` 1 to 48 (default 24). The menu's People scan, at most every 250 ms: asked more often, it gives the last answer. |
| `vh.nearby_vehicles([radius [, max]]) -> {entity, ...}` | Since 2026-12-20. The vehicles around the player, nearest first: the game's nearby-vehicle list of the player and, beyond 30 m, of the three nearest people (the same guarded scan as People). `radius` above 0 up to 120 m (default 60), `max` 1 to 32 (default 16). At most every 250 ms: asked more often, it gives the last answer. |
| `vh.row(tab, row [, value]) -> ok, state` or `nil, why` | Since 2026-12-20, needs `permissions = menu`. Runs a row of the menu the way a click does: `tab` is the tab's name as the menu shows it (`"View"`, `"Time & weather"`), `row` the row's label (a part of a combined row as `"Freeze world AI › ON"`). A switch flips, or is set with `true` / `false`; a choice steps on, or is set with its number from 1; a button runs. `state` is the switch's new value, the choice's number or `nil`. Rows marked risky or asking for a confirmation, locked rows and Lab rows with Labs off are refused (`why` says so); each run is logged. |
| `vh.row_state(tab, row) -> ok, state` or `nil, why` | Since 2026-12-20. Reads a switch (`true` / `false`) or a choice (its number from 1) without changing it; no permission needed. |
| `vh.throw(entity, vx, vy, vz) -> ok` | Since 2026-12-20, needs `permissions = natives`. Throws a person or thing at that speed (m/s, at most 80), the way *Shockwave* does it: a person is knocked over first. `false` for the player, their car, the other character, bodyguards and people sitting in a vehicle. |
| `vh.key_down(key) -> bool` | Since 2026-12-19. The key is held now (names as for `vh.hotkey`), while the game window is in front. ViceHook 0.12's name. |

### The game's hint box, tips and toasts; guides

Since 2026-12-19. ViceHook 0.14+'s `vh.hud` names, for the three messages VINCØ can show (build 1.0.2.1; on another
build the text comes as the menu's notification and the functions give nil).

| Function | What it does |
|---|---|
| `vh.hud.hint(body [, title [, seconds]]) -> id or nil` | The game's hint box, the one its own tutorials use. 8 s by default. |
| `vh.hud.tip(text [, seconds])`, `vh.hud.toast(text [, seconds]) -> id or nil` | A tip (7.5 s) or a toast (5 s). |
| `vh.hud.clear(id)` | Takes a hint down early. |
| `vh.guide([steps [, title]]) -> bool` | Plays `steps` (a table of strings) one after the other in the hint box, each 6 to 15 s by its length; without `steps`, the mod's `guide.txt`. Another guide stops the one playing. |

- Texts are UTF-8, 1 to 255 bytes; seconds above 0, up to 60. Anything else is an error.
- `guide.txt` beside `main.lua`: one step per line, `title: ...` sets the box's title (default: the mod's name), `#`
  starts a comment, at most 40 steps. It plays once by itself the first time the mod is switched on (remembered in
  `ViceMenu_Guides.ini`), and from GUIDE on the mod's card in *MODS › Built-in* at any time.

VINCØ's own, since 2026-12-19 (not in ViceHook; ask with `vh.has("cash_add")`):

| Function | What it does |
|---|---|
| `vh.cash() -> dollars or nil` | The wallet, read with the game's own getter. nil when it can't be read (no save loaded). |
| `vh.cash_add(amount) -> ok, message` | Pays `amount` ($1 to $5,000) into the wallet as a game reward (the game's own pay-in; the save keeps it). Never past the game's $20,000 wallet; one booking at a time (a few seconds apart). |
| `vh.cash_take(amount) -> ok, message` | Takes `amount` ($1 to $20,000) from the wallet as a price (the game's own pay-out, the one it uses for used-up items; method: ViceHook 0.14-0.16, MIT). Only when the wallet holds it. |
| `vh.dim(alpha [, ms [, caption]])` | A black layer over the game (under the menu), faded to `alpha` (0 to 1) over `ms` (default 500), with an optional line of text. It lifts by itself 30 s after the last call, and when the mod is switched off or reloads. The game's own fade needs arguments no one has documented yet. |

```lua
vh.after(0, function()            -- a "sleep" in three lines
  vh.dim(1, 1500, "Sleeping ..."); vh.wait(2500)
  vh.native("CLOCK::SET_CLOCK_TIME", 7, 0, 0, false); vh.dim(0, 1500)
end)
```

The game's events, seen every 200 ms:

| Event | When | Value |
|---|---|---|
| `player_spawned` | a new player ped, or the player alive again | `{}` |
| `player_died` | the player dies | `{}` |
| `entered_vehicle`, `left_vehicle` | the player gets in or out of a vehicle | `{}` |
| `wanted_changed` | the wanted level changes | `{level = 2, was = 0}` |
| `menu_opened`, `menu_closed` | VINCØ opens or closes | `{}` |
| `mod_loaded` | a Lua mod loaded | `{mod = "<folder>"}` |

```lua
vh.on("wanted_changed", function(_, v)
  if v.level > v.was then vh.notify("Wanted level " .. v.level) end
end)
vh.every(5000, function() vh.store.set("last_seen", os.time()) end)
```

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
