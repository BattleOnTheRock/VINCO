# Every function of the Lua interface

[← Lua mods](lua-api.md)

<!-- Written by tools/lua_docs.py out of the source, docs/lua-api.md and sdk/lua/reference.txt: do not edit it here. -->

Interface **1.1**, 181 functions. For looking things up; [lua-api.md](lua-api.md) explains how they belong together, and [lua-changes.md](lua-changes.md) says what is new in which version.

**The same for all of them.** Square brackets: may be left out. A value of the wrong kind or outside its limits is an error with file and line, and an error nobody catches ends the mod. What only does not work *now* answers `nil` or `false`. A function whose *permission* your manifest does not name is an error that says what to add; one the player has not allowed is the error *the player has not allowed this mod "..."*: ask `vh.allowed` first. In the examples `page` is a page of the mod and `me` the player. A test runs every one of them.

**The mod, time and events:** [`vh.allowed`](#vhallowed) · [`vh.api`](#vhapi) · [`vh.has`](#vhhas) · [`vh.log`](#vhlog) · [`vh.notify`](#vhnotify) · [`vh.translate`](#vhtranslate) · [`vh.version`](#vhversion) · [`vh.on_frame`](#vhon_frame) · [`vh.on_stop`](#vhon_stop) · [`vh.on_talk`](#vhon_talk) · [`vh.emit`](#vhemit) · [`vh.off`](#vhoff) · [`vh.on`](#vhon) · [`vh.after`](#vhafter) · [`vh.cancel`](#vhcancel) · [`vh.cancel_all`](#vhcancel_all) · [`vh.clock`](#vhclock) · [`vh.every`](#vhevery) · [`vh.game_time`](#vhgame_time) · [`vh.paused`](#vhpaused) · [`vh.ticks`](#vhticks) · [`vh.wait`](#vhwait)  
**Natives, models, spawning:** [`vh.joaat`](#vhjoaat) · [`vh.native`](#vhnative) · [`vh.find_model`](#vhfind_model) · [`vh.model_key`](#vhmodel_key) · [`vh.model_name`](#vhmodel_name) · [`vh.ask_object`](#vhask_object) · [`vh.asked_object`](#vhasked_object) · [`vh.spawn_object`](#vhspawn_object) · [`vh.spawn_ped`](#vhspawn_ped) · [`vh.spawn_vehicle`](#vhspawn_vehicle) · [`vh.add_part`](#vhadd_part) · [`vh.give_weapon`](#vhgive_weapon) · [`vh.remove_part`](#vhremove_part) · [`vh.hands_up`](#vhhands_up) · [`vh.go_limp`](#vhgo_limp) · [`vh.anim_play`](#vhanim_play) · [`vh.session`](#vhsession) · [`vh.vehicle_parts`](#vhvehicle_parts)  
**Pages of the menu, keys:** [`vh.page`](#vhpage) · [`page:action`](#pageaction) · [`page:toggle`](#pagetoggle) · [`page:choice`](#pagechoice) · [`page:slider`](#pageslider) · [`page:section`](#pagesection) · [`page:info`](#pageinfo) · [`page:status`](#pagestatus) · [`page:link`](#pagelink) · [`page:help`](#pagehelp) · [`page:no_profile`](#pageno_profile) · [`page:set`](#pageset) · [`page:key`](#pagekey) · [`page:settings`](#pagesettings) · [`page:clear`](#pageclear) · [`page:title`](#pagetitle) · [`page:open`](#pageopen) · [`vh.back`](#vhback) · [`vh.open_page`](#vhopen_page) · [`vh.open_wardrobe`](#vhopen_wardrobe) · [`vh.ask_text`](#vhask_text) · [`vh.row`](#vhrow) · [`vh.row_state`](#vhrow_state) · [`vh.widget_look`](#vhwidget_look) · [`vh.shown`](#vhshown) · [`vh.hotkey`](#vhhotkey) · [`vh.key_code`](#vhkey_code) · [`vh.key_down`](#vhkey_down)  
**Settings and bundles:** [`vh.settings`](#vhsettings) · [`vh.bundle`](#vhbundle)  
**Files, JSON, storage:** [`vh.read_file`](#vhread_file) · [`vh.write_file`](#vhwrite_file) · [`vh.json.encode`](#vhjsonencode) · [`vh.json.decode`](#vhjsondecode) · [`vh.store.get`](#vhstoreget) · [`vh.store.set`](#vhstoreset) · [`vh.store.delete`](#vhstoredelete) · [`vh.store.keys`](#vhstorekeys) · [`vh.store.clear`](#vhstoreclear) · [`vh.save_state`](#vhsave_state)  
**Notes, questions, the phone:** [`vh.note`](#vhnote) · [`vh.task_line`](#vhtask_line) · [`vh.prompt`](#vhprompt) · [`vh.talk`](#vhtalk) · [`vh.call`](#vhcall) · [`vh.decide`](#vhdecide) · [`vh.note_close`](#vhnote_close) · [`vh.note_keys`](#vhnote_keys) · [`vh.guide`](#vhguide) · [`vh.hud.hint`](#vhhudhint) · [`vh.hud.tip`](#vhhudtip) · [`vh.hud.toast`](#vhhudtoast) · [`vh.hud.clear`](#vhhudclear) · [`vh.meter`](#vhmeter) · [`vh.dim`](#vhdim) · [`vh.phone_app`](#vhphone_app) · [`vh.phone_remove`](#vhphone_remove) · [`vh.phone_badge`](#vhphone_badge) · [`vh.phone_open`](#vhphone_open) · [`vh.phone_call`](#vhphone_call)  
**Screens:** [`vh.game_screens`](#vhgame_screens) · [`vh.screen`](#vhscreen) · [`vh.screen_open`](#vhscreen_open) · [`vh.screen_close`](#vhscreen_close) · [`vh.screen_refresh`](#vhscreen_refresh)  
**The world, people, money:** [`vh.delete`](#vhdelete) · [`vh.release`](#vhrelease) · [`vh.take_back`](#vhtake_back) · [`vh.adopt`](#vhadopt) · [`vh.throw`](#vhthrow) · [`vh.aimed_entity`](#vhaimed_entity) · [`vh.nearby_people`](#vhnearby_people) · [`vh.nearby_vehicles`](#vhnearby_vehicles) · [`vh.ray`](#vhray) · [`vh.model_size`](#vhmodel_size) · [`vh.water_at`](#vhwater_at) · [`vh.road_near`](#vhroad_near) · [`vh.street`](#vhstreet) · [`vh.gps_route`](#vhgps_route) · [`vh.doors_near`](#vhdoors_near) · [`vh.door_lock`](#vhdoor_lock) · [`vh.places_near`](#vhplaces_near) · [`vh.place_open`](#vhplace_open) · [`vh.hazard_lights`](#vhhazard_lights) · [`vh.horn`](#vhhorn) · [`vh.car_mine`](#vhcar_mine) · [`vh.car_picture`](#vhcar_picture) · [`vh.face_picture`](#vhface_picture) · [`vh.paint_colour`](#vhpaint_colour) · [`vh.weapon`](#vhweapon) · [`vh.hit_bone`](#vhhit_bone) · [`vh.wears`](#vhwears) · [`vh.outfit`](#vhoutfit) · [`vh.wear_uniform`](#vhwear_uniform) · [`vh.wear_own`](#vhwear_own) · [`vh.story_person`](#vhstory_person) · [`vh.say`](#vhsay) · [`vh.speaking`](#vhspeaking) · [`vh.last_line`](#vhlast_line) · [`vh.hush`](#vhhush) · [`vh.lines`](#vhlines) · [`vh.cash`](#vhcash) · [`vh.bank`](#vhbank) · [`vh.cash_add`](#vhcash_add) · [`vh.cash_take`](#vhcash_take) · [`vh.bank_add`](#vhbank_add) · [`vh.bank_take`](#vhbank_take) · [`vh.ledger`](#vhledger) · [`vh.ledger_note`](#vhledger_note) · [`vh.give_item`](#vhgive_item) · [`vh.take_item`](#vhtake_item) · [`vh.mission`](#vhmission) · [`vh.units`](#vhunits) · [`vh.scene`](#vhscene) · [`vh.speedometer_cruise`](#vhspeedometer_cruise)  
**Goods and weather:** [`vh.goods`](#vhgoods) · [`vh.weather`](#vhweather) · [`vh.weather_name`](#vhweather_name)  
**What you carry:** [`vh.carried`](#vhcarried)  
**Markers on the map:** [`vh.map_places`](#vhmap_places) · [`vh.marker_add`](#vhmarker_add) · [`vh.marker_add_for`](#vhmarker_add_for) · [`vh.marker_remove`](#vhmarker_remove) · [`vh.marker_colour`](#vhmarker_colour) · [`vh.marker_move`](#vhmarker_move) · [`vh.marker_name`](#vhmarker_name) · [`vh.marker_scale`](#vhmarker_scale) · [`vh.marker_sprite`](#vhmarker_sprite)  
**Drawing:** [`vh.world_to_screen`](#vhworld_to_screen) · [`vh.draw_over`](#vhdraw_over) · [`vh.draw_as`](#vhdraw_as) · [`vh.draw_rect`](#vhdraw_rect) · [`vh.draw_text`](#vhdraw_text) · [`vh.draw_icon`](#vhdraw_icon) · [`vh.draw_mark`](#vhdraw_mark) · [`vh.draw_arrow`](#vhdraw_arrow) · [`vh.draw_arrow3d`](#vhdraw_arrow3d) · [`vh.hold_lights`](#vhhold_lights) · [`vh.hold_camera`](#vhhold_camera) · [`vh.play_camera`](#vhplay_camera) · [`vh.camera_path`](#vhcamera_path)  

## The mod, time and events

### <a id="vhallowed"></a>`vh.allowed`

may this mod use the functions of this [group](lua-api.md#permissions)? Changes when the player changes their mind

`vh.allowed(group)` -> `bool`

Since 1.1 · no permission

- A name that is no group is an error, so a spelling mistake does not look like a no.

```lua
if vh.allowed("cash") then vh.cash_add(50) else vh.notify("No pay: you have not allowed it") end
```

### <a id="vhapi"></a>`vh.api`

the [version of the interface](lua-api.md#versions-of-the-interface), `"1.1"`

`vh.api()` -> `text a.b`

Since 1.1 · no permission

- Mods that shall run with VINCØ 1.0 as well ask vh.has("api") first: 1.0 does not have this function.

```lua
if vh.has("api") then vh.log("interface " .. vh.api()) else vh.log("interface 1.0") end
```

### <a id="vhhas"></a>`vh.has`

is there such a function? `vh.has("draw_icon")`, `vh.has("store.keys")`. True also when your manifest does not name its permission

`vh.has(path)` -> `bool`

Since 1.0 · no permission

```lua
if vh.has("settings") then vh.log("this VINCØ draws settings by itself") end
```

### <a id="vhlog"></a>`vh.log`

one line in the log, any values. The last 20 stand beside the mod on the page *Lua scripts*

`vh.log(...)`

Since 1.0 · no permission

```lua
vh.log("loaded", vh.mod.version, true, nil)
```

### <a id="vhnotify"></a>`vh.notify`

a short message on the screen

`vh.notify(text)`

Since 1.0 · no permission

```lua
vh.notify("The shop is open")
```

### <a id="vhtranslate"></a>`vh.translate`

the text in the language of the menu when it knows it, else the same text

`vh.translate(text)` -> `text`

Since 1.0 · no permission

```lua
vh.log(vh.translate("Settings"))
```

### <a id="vhversion"></a>`vh.version`

always `"0.12.0"`, the first interface, which old mods ask for. It does not grow: use `vh.api`, or `vh.has` for one function

`vh.version()` -> `text a.b.c`

Since 1.0 · no permission

- It never grows. Use vh.api and vh.has for what your mod needs.

```lua
vh.log("first interface " .. vh.version())
```

### <a id="vhon_frame"></a>`vh.on_frame`

every tick, for as long as the mod runs

`vh.on_frame(fn)`

Since 1.0 · no permission

- What takes long here makes the game stutter. Look for things in vh.every and only draw here.

```lua
vh.on_frame(function() vh.draw_text("Hello", 0.5, 0.1, 0.03, 0xFFFFFFFF, 1) end)
```

### <a id="vhon_stop"></a>`vh.on_stop`

runs when the mod ends: switched off, loaded again, or stopped by an error. `fn(why)` hears which one it is (in testing): `"off"`, `"reload"`, `"load"`, `"undo"`, `"fresh"`, `"needs"`, `"error"`. See [Giving back](lua-api.md#giving-back)

`vh.on_stop(fn)`

Since 1.0 · no permission

- vh.wait is an error in it: there is no later.
- The function hears why the mod ends: "off", "reload", "load", "undo", "fresh", "needs" or "error".
- After "load", "undo" and "fresh" the store of the other state comes: what is written in there is not kept.

```lua
vh.on_stop(function(why) vh.log("bye", why) end)
```

### <a id="vhon_talk"></a>`vh.on_talk`

`fn(ped)` when the player wants to talk to somebody (the short right click). Answer `true` and this person is yours; else the next mod is asked, then the menu. One for each mod, `nil` takes it back

`vh.on_talk(fn or nil)`

Since 1.0 · no permission

- Only the answer true takes the person. A mod has one such function: the second takes the place of the first.

```lua
vh.on_talk(function(ped) return false end)
vh.on_talk(nil)
```

### <a id="vhemit"></a>`vh.emit`

tells an event to all mods, yours too, in the next tick. The value: anything JSON can hold, at most 32 KiB

`vh.emit(event, [value])` -> `true`

Since 1.0 · no permission

- A function, an entity or a table with texts and numbers as keys is an error: send tostring(entity).

```lua
vh.emit("shop_open", {from = "my-shop", until_hour = 20})
```

### <a id="vhoff"></a>`vh.off`

stops listening

`vh.off(id)` -> `bool`

Since 1.0 · no permission

```lua
local id = vh.on("shop_open", function() end)
vh.log(vh.off(id))          -- true
vh.log(vh.off(id))          -- false: it is gone already
```

### <a id="vhon"></a>`vh.on`

calls `fn(event, value)` when this [event](lua-api.md#events) is told. `"*"` in place of its name hears all of them

`vh.on(event or "*", fn)` -> `id`

Since 1.0 · no permission

- What others send can be anything: look at the kind of each field before you use it.

```lua
vh.on("shop_open", function(event, v)
  if type(v) == "table" and type(v.from) == "string" then vh.log(v.from .. " has opened") end
end)
```

### <a id="vhafter"></a>`vh.after`

once, after that time. 0: the next tick

`vh.after(ms, fn)` -> `id`

Since 1.0 · no permission

```lua
vh.after(500, function() vh.notify("Half a second later") end)
```

### <a id="vhcancel"></a>`vh.cancel`

ends a timer of `vh.after` or `vh.every`; false when it is over already

`vh.cancel(id)` -> `bool`

Since 1.0 · no permission

```lua
local id = vh.after(500, function() vh.notify("never") end)
vh.cancel(id)
```

### <a id="vhcancel_all"></a>`vh.cancel_all`

ends all timers of the mod

`vh.cancel_all()` -> `count`

Since 1.0 · no permission

```lua
vh.every(1000, function() end)
vh.log(vh.cancel_all() .. " timers ended")
```

### <a id="vhclock"></a>`vh.clock`

a fine clock for measuring, how many natives this mod has called so far, and how long the menu has waited for the game inside of calls (a vehicle being made)

`vh.clock()` -> `ms with fractions, natives called, ms waited`

Since 1.0 · no permission

```lua
local before = vh.clock()
for i = 1, 1000 do local _ = i * i end
vh.log(string.format("%.3f ms", vh.clock() - before))
```

### <a id="vhevery"></a>`vh.every`

again and again. What was missed is not made up for

`vh.every(ms, fn)` -> `id`

Since 1.0 · no permission

- The first call comes after ms, not at once.

```lua
local left, id = 3, nil
id = vh.every(1000, function()
  left = left - 1
  if left == 0 then vh.cancel(id) end
end)
```

### <a id="vhgame_time"></a>`vh.game_time`

the game's own timer

`vh.game_time()` -> `integer ms`

Since 1.0 · no permission

```lua
vh.log(vh.game_time())
```

### <a id="vhpaused"></a>`vh.paused`

does the world stand still?

`vh.paused()` -> `bool`

Since 1.0 · no permission

```lua
vh.every(1000, function() if not vh.paused() then vh.log("the world goes on") end end)
```

### <a id="vhticks"></a>`vh.ticks`

the clock of the mods. It stands in a pause

`vh.ticks()` -> `integer ms`

Since 1.0 · no permission

```lua
local till = vh.ticks() + 60000
vh.log((till - vh.ticks()) // 1000 .. " s left")
```

### <a id="vhwait"></a>`vh.wait`

waits without holding the game, in functions of `vh.after` and `vh.every` only

`vh.wait([ms = 0])`

Since 1.0 · no permission

- In main.lua itself, in a row's function, in vh.on_frame and in vh.on it is an error: begin with vh.after(0, ...).

```lua
vh.after(0, function()
  vh.notify("One")
  vh.wait(1000)
  vh.notify("Two")
end)
```

## Natives, models, spawning

### <a id="vhjoaat"></a>`vh.joaat`

the hash the game makes of a name, whatever the capitals

`vh.joaat(text)` -> `integer`

Since 1.0 · no permission

```lua
vh.log(vh.joaat("weapon_pistol") == vh.joaat("WEAPON_PISTOL"))     -- true
```

### <a id="vhnative"></a>`vh.native`

calls a function of the game, see [above](lua-api.md#calling-the-game)

`vh.native(name, ...)` -> `what the native gives`

Since 1.0 · permission `natives`

- A wrong name, a wrong number of arguments or one of the wrong kind is an error that says which.
- When the player did not allow what this native does (police, world, spawn), that is an error, too: ask vh.allowed first, or use pcall.

```lua
local player = vh.native("PLAYER::PLAYER_PED_ID")
local at = vh.native("ENTITY::GET_ENTITY_COORDS", player, true)
vh.log(at.x, at.y, at.z)
```

### <a id="vhfind_model"></a>`vh.find_model`

the key of the model with this name, which has to be exactly as the library shows it; kind is `vehicle`, `ped` or `object`

`vh.find_model(name)` -> `key, kind; or nil`

Since 1.0 · no permission

```lua
local car = vh.nearby_vehicles()[1]
local name = car and vh.model_name(vh.model_key(car))
local key, kind = nil, nil
if name then key, kind = vh.find_model(name) end
vh.log(key and kind or "no such model")
```

### <a id="vhmodel_key"></a>`vh.model_key`

the key of the model of somebody or something

`vh.model_key(entity)` -> `integer or nil`

Since 1.0 · no permission

- nil for something that is gone.

```lua
local car = vh.nearby_vehicles()[1]
if car then vh.log(vh.model_key(car)) end
```

### <a id="vhmodel_name"></a>`vh.model_name`

the name that belongs to such a key, in the lists of the menu

`vh.model_name(key)` -> `name, kind; or nil`

Since 1.0 · no permission

```lua
local car = vh.nearby_vehicles()[1]
local name = car and vh.model_name(vh.model_key(car))
vh.log(name or "no car here, or a model without a name")
```

### <a id="vhask_object"></a>`vh.ask_object`

asks for a thing without holding the game up. A no says why: `"off"` (experimental spawning), `"full"`, `"busy"` (eight of yours are on their way) or `"no"` (in testing)

`vh.ask_object(model, vector)` -> `ticket; or nil, why`

Since 1.1 · permission `spawn`

- The game goes on meanwhile, and so does your mod. nil with a word: "off", "full", "busy" (eight are on their way) or "no". In testing: not seen in the game yet.

```lua
vh.after(0, function()
  local ticket = vh.ask_object(vh.find_model("the name of a thing in the library"), {x = 100, y = 200, z = 11})
  local thing, why = nil, "waiting"
  while ticket and why == "waiting" do vh.wait(1) thing, why = vh.asked_object(ticket) end
  if thing then vh.log("there it stands") end
end)
```

### <a id="vhasked_object"></a>`vh.asked_object`

what came of it: `"waiting"` until the game has the model, then once the thing or `"no"`. It is yours like one of `vh.spawn_object`. Look again every picture with `vh.wait(1)`. When your mod ends first, the thing goes as soon as it comes (in testing)

`vh.asked_object(ticket)` -> `entity; or nil, why`

Since 1.1 · permission `spawn`

- "waiting" until the game has the model, which can take seconds. The thing, or "no", is told once.

```lua
local ticket = vh.ask_object(vh.find_model("the name of a thing in the library"), {x = 100, y = 200, z = 11}) or 0
local thing, why = vh.asked_object(ticket)
if not thing and why ~= "waiting" then vh.log("the game has none") end
```

### <a id="vhspawn_object"></a>`vh.spawn_object`

makes a thing; its heading is not used

`vh.spawn_object(model, vector, [heading = 0])` -> `entity or nil`

Since 1.0 · permission `spawn`

- nil when experimental spawning is off or the game made none: always look.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local key = vh.find_model("the name of a thing in the library")
local thing = key and vh.spawn_object(key, at)
if thing then vh.release(thing) end
```

### <a id="vhspawn_ped"></a>`vh.spawn_ped`

makes a person or an animal

`vh.spawn_ped(model, vector, [heading = 0])` -> `entity or nil`

Since 1.0 · permission `spawn`

- nil when experimental spawning is off or the game made nobody: always look.

```lua
local somebody = vh.nearby_people()[1]
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local twin = somebody and vh.spawn_ped(vh.model_key(somebody), {x = at.x + 2, y = at.y, z = at.z})
if twin then vh.release(twin) end
```

### <a id="vhspawn_vehicle"></a>`vh.spawn_vehicle`

makes a vehicle. `model` is the key from `vh.find_model` or `vh.model_key`, the heading in radians. `nil` when *SETTINGS › Labs › experimental spawning* is off or the game made none. The game may stand for a moment until the model is there What your mod made stays its own until it deletes or releases it, and the menu lets go of the rest when the mod ends. A mod can have 1,024 such things in the world at once: with all of them still there the answer is `nil, "full"`, and the log says so once (in testing)

`vh.spawn_vehicle(model, vector, [heading = 0])` -> `entity or nil`

Since 1.0 · permission `spawn`

- nil when experimental spawning is off or the game made none: always look.

```lua
local near = vh.nearby_vehicles()[1]
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local car = near and vh.spawn_vehicle(vh.model_key(near), {x = at.x + 4, y = at.y, z = at.z}, math.rad(90))
if car then vh.release(car) else vh.notify("No car could be made here") end
```

### <a id="vhadd_part"></a>`vh.add_part`

puts a part on

`vh.add_part(entity, part id)` -> `bool`

Since 1.0 · permission `spawn`

- The numbers of the parts come from vh.vehicle_parts of another car of the same model.

```lua
local cars = vh.nearby_vehicles()
local one, two = cars[1], cars[2]
if one and two and vh.model_key(one) == vh.model_key(two) then
  for _, part in ipairs((vh.vehicle_parts(one))) do vh.add_part(two, part) end
end
```

### <a id="vhgive_weapon"></a>`vh.give_weapon`

the hash or the name of a weapon

`vh.give_weapon(ped, hash or name)` -> `bool`

Since 1.0 · permission `spawn`

```lua
vh.give_weapon(me, "weapon_pistol")
```

### <a id="vhremove_part"></a>`vh.remove_part`

takes one off

`vh.remove_part(entity, part id)` -> `bool`

Since 1.0 · permission `spawn`

```lua
local car = vh.nearby_vehicles()[1]
local parts = car and vh.vehicle_parts(car)
if parts and parts[1] then vh.remove_part(car, parts[1]) end
```

### <a id="vhhands_up"></a>`vh.hands_up`

somebody raises the hands: 1 to 20,000 ms, 10,000 when left out, -1 for good

`vh.hands_up(ped, [ms = 10000], [towards])` -> `bool`

Since 1.0 · permission `natives`

```lua
local ped = vh.nearby_people()[1]
if ped and not vh.story_person(ped) then vh.hands_up(ped, 5000) end
```

### <a id="vhgo_limp"></a>`vh.go_limp`

in testing: the game lets go of somebody's body for `ms` to `most` milliseconds (1 to 20,000), then they get up by themselves. `kind`: `relax` (left out: they sink down), `script` (they fight for balance) or `plain`. Never anybody of the story or of a mission, a guard, an animal, the dead or somebody in a vehicle; the player's own figure may be let go of on foot. A no says why in a word, as `vh.throw` does

`vh.go_limp(ped, ms, [most = ms], [kind = "relax"])` -> `true; or false, why`

Since 1.1 · permission `natives`

- In testing. The second answer says why not, in a word: those of vh.throw, or that the game refused it. Yes means taken on, not fallen: look with IS_PED_RAGDOLL a moment later.
- They get up by themselves when the time is over. "relax" sinks down, "script" fights for balance, "plain" is a simple fall.

```lua
local ped = vh.nearby_people()[1]
if ped then vh.log(vh.go_limp(ped, 1500, 3000)) end
```

### <a id="vhanim_play"></a>`vh.anim_play`

in testing: somebody plays one clip of the game, by the names of its dictionary and its own. The dictionary has to be loaded (`"not loaded"`). `ms`: how long, -1 when left out; `flags`: 1 (left out) again and again, 0 once; `blend`: how many seconds it fades in and out, 0.25 when left out. For the same people as `vh.go_limp`

`vh.anim_play(ped, dictionary, clip, [ms = -1], [flags = 1], [blend = 0.25])` -> `true; or false, why`

Since 1.1 · permission `natives`

- In testing. Ask for the dictionary first (STREAMING::REQUEST_ANIM_DICT with vh.joaat of its name): until HAS_ANIM_DICT_LOADED says yes the answer is false, "not loaded".
- End it with TASK::STOP_ANIM_TASK. In flags, 1 plays it again and again; ms is how long, -1 without an end of its own.

```lua
local dict = "gameplay@behaviors@tripping@unarmed@run"
local ped = vh.nearby_people()[1]
if ped then vh.log(vh.anim_play(ped, dict, "fwd_001", -1, 0)) end
```

### <a id="vhsession"></a>`vh.session`

the same number as long as the game runs, another one after its next start

`vh.session()` -> `integer`

Since 1.0 · no permission

- Keep it beside what holds only until the game is closed.

```lua
if vh.store.get("session") ~= vh.session() then vh.log("a new start of the game") end
vh.store.set("session", vh.session())
```

### <a id="vhvehicle_parts"></a>`vh.vehicle_parts`

the numbers of the parts on a vehicle. The second value says whether the list is complete

`vh.vehicle_parts(entity)` -> `list of part ids, bool`

Since 1.0 · no permission

```lua
local car = vh.nearby_vehicles()[1]
if car then
  local parts, complete = vh.vehicle_parts(car)
  vh.log(#parts .. (complete and " parts" or " parts at least"))
end
```

## Pages of the menu, keys

### <a id="vhpage"></a>`vh.page`

a new page

`vh.page(title)` -> `page`

Since 1.0 · no permission

```lua
local shop = vh.page("My shop")
shop:info("Nothing here yet")
```

### <a id="pageaction"></a>`page:action`

a button

`page:action(label, fn)` -> `row number`

Since 1.0 · no permission

```lua
page:action("Say hello", function() vh.notify("Hello") end)
```

### <a id="pagetoggle"></a>`page:toggle`

a switch; `fn(on)` after each change

`page:toggle(label, on, [fn])` -> `row number`

Since 1.0 · no permission

- It is not kept over a restart: use vh.settings for that, or the store.

```lua
page:toggle("Sound", true, function(on) vh.log(on) end)
```

### <a id="pagechoice"></a>`page:choice`

one of a list of texts; `at` and `fn(number)` count from 1

`page:choice(label, options, [at = 1], [fn])` -> `row number`

Since 1.0 · no permission

```lua
page:choice("Side", {"left", "right"}, 2, function(n) vh.log("option " .. n) end)
```

### <a id="pageslider"></a>`page:slider`

a number, at most 201 steps; `fn(value)` after each change. The unit stands behind the number, `"$"` in front

`page:slider(label, low, high, step, [value = low], [fn], [unit])` -> `row number`

Since 1.0 · no permission

- low, high and step have to give at most 201 values, else it is an error.

```lua
page:slider("Pay", 50, 500, 50, 200, function(value) vh.log(value) end, "$")
```

### <a id="pagesection"></a>`page:section`

a heading

`page:section(title)`

Since 1.0 · no permission

```lua
page:section("Work")
```

### <a id="pageinfo"></a>`page:info`

a note over the whole width

`page:info(text)`

Since 1.0 · no permission

```lua
page:info("Sit in a car first.")
```

### <a id="pagestatus"></a>`page:status`

shows what `fn()` answers, asked twice a second while the page is on the screen

`page:status(label, fn)` -> `row number`

Since 1.0 · no permission

- Its function runs twice a second while the page is on the screen: keep it short.

```lua
page:status("Money", function() return "$" .. (vh.cash() or 0) end)
```

### <a id="pagelink"></a>`page:link`

goes to another page of the mod

`page:link(label, page)`

Since 1.0 · no permission

```lua
local more = vh.page("More")
page:link("More of it", more)
```

### <a id="pagehelp"></a>`page:help`

the text beside the row you added last

`page:help(text)`

Since 1.0 · no permission

```lua
page:toggle("Sound", true)
page:help("A tone with each message.")
```

### <a id="pageno_profile"></a>`page:no_profile`

keeps the switch, choice or slider you added last out of the player's [profiles](lua-api.md#profiles), for one that starts something now

`page:no_profile()`

Since 1.1 · no permission

- For switches that start something now, such as "On duty". Rows of vh.settings are always part of a profile.

```lua
page:toggle("On duty", false, function(on) vh.log(on) end)
page:no_profile()
```

### <a id="pageset"></a>`page:set`

what a switch, a choice or a slider shows; its function is not called

`page:set(row, value)`

Since 1.0 · no permission

```lua
local row = page:toggle("Lights", false)
page:set(row, true)
```

### <a id="pagekey"></a>`page:key`

a key the player can change here. `key` is the [name](lua-api.md#keys-and-the-menus-own-rows) of the first one, a text, or `nil` for none. `fn()` when it is pressed while the menu is closed. The choice is kept in the store as `key.<id>`

`page:key(id, label, key or nil, fn)` -> `row number`

Since 1.0 · no permission

- A key somebody else needs is refused as the first one. nil: the player chooses.

```lua
page:key("wave", "Key for hello", nil, function() vh.notify("Hello") end)
```

### <a id="pagesettings"></a>`page:settings`

a whole block of settings, see below

`page:settings(list, [changed])` -> `table id -> value`

Since 1.0 · no permission

- New mods better use vh.settings: it stays out of the store and is part of a profile.

```lua
local cfg = page:settings({{id = "sound", label = "Sound", default = true}}, function(id, value) vh.log(id, value) end)
vh.log(cfg.sound)
```

### <a id="pageclear"></a>`page:clear`

takes all rows away, also from inside the function of one of them

`page:clear()`

Since 1.0 · no permission

```lua
page:info("old")
page:clear()
page:info("new")
```

### <a id="pagetitle"></a>`page:title`

another title

`page:title(text)`

Since 1.0 · no permission

```lua
page:title("Closed until tomorrow")
```

### <a id="pageopen"></a>`page:open`

shows this page

`page:open()`

Since 1.0 · no permission

```lua
page:action("Show me", function() page:open() end)
```

### <a id="vhback"></a>`vh.back`

one page back

`vh.back()`

Since 1.0 · no permission

```lua
page:action("Done", function() vh.back() end)
```

### <a id="vhopen_page"></a>`vh.open_page`

opens the menu on the page of **your mod** with this title, without one on the first; false when the menu cannot open now. A title none of your pages has is an error

`vh.open_page([title])` -> `bool`

Since 1.0 · no permission

- False when the menu cannot open now. A title none of your pages has is an error.

```lua
local list = vh.page("My list")
list:info("Empty")
if not vh.open_page("My list") then vh.notify("Not now") end
```

### <a id="vhopen_wardrobe"></a>`vh.open_wardrobe`

opens the wardrobe of the menu: the player changes clothes where they stand, with their own clothes and the whole catalogue. False when the menu cannot open now

`vh.open_wardrobe()` -> `bool`

Since 1.1 · no permission

```lua
page:action("Change clothes", function()
  if not vh.open_wardrobe() then vh.notify("Not now") end
end)
```

### <a id="vhask_text"></a>`vh.ask_text`

the player types a line; `fn(text)` after Enter. After Esc nothing is called. One question at a time for all mods. While the apps on the phone are open it is written there

`vh.ask_text(title, [start], fn)`

Since 1.0 · no permission

```lua
page:action("Name it", function()
  vh.ask_text("Name of the boat", "Marlin", function(text) vh.notify("Welcome aboard the " .. text) end)
end)
```

### <a id="vhrow"></a>`vh.row`

uses a row of the menu by the names on the screen: `vh.row("Wanted", "Never wanted", true)`. Without a value a switch flips, a button runs, a choice moves on. Risky rows and those with a question are refused. A mod you switch on or off this way starts or stops when the call into your mod is over

`vh.row(tab, row, [value])` -> `true, state; or nil, why`

Since 1.0 · permission `menu`

- It answers nil and a reason when there is no such row, when it is risky, or when it asks a question: nothing was done then.

```lua
local ok, state = vh.row("Wanted", "Never wanted")
if not ok then vh.log("not used: " .. tostring(state)) end
```

### <a id="vhrow_state"></a>`vh.row_state`

reads such a row

`vh.row_state(tab, row)` -> `true, state; or nil, why`

Since 1.0 · no permission

```lua
local ok, state = vh.row_state("Wanted", "Never wanted")
vh.log(ok and tostring(state) or "no such row")
```

### <a id="vhwidget_look"></a>`vh.widget_look`

how a widget looks, `"all"` for all of them: `{size = 60 to 160, opacity = 20 to 100, design = 1 to 8}` (7 is Slate; weather, speedometer, status, wanted, weapon, compass and minimap do not have it and stay as they are; 8 is Modern, the look of new players). What you leave out stays

`vh.widget_look(name, [{size, opacity, design}])` -> `{size, opacity, design} or nil`

Since 1.0 · permission `menu`

- Ask the player before you change how their displays look, and keep what it was.

```lua
local was = vh.widget_look("all")
if was then vh.log(was.size, was.opacity, was.design) end
```

### <a id="vhshown"></a>`vh.shown`

has the menu a display for this value? Then leave yours away, so that nothing stands on the screen twice. `place` is where it stands: `{x, y, w, h}`, so that yours can go beside it. `nil`: a value the menu does not know. See below

`vh.shown(value, [tell])` -> `true, {x, y, w, h}; false; or nil`

Since 1.0 · no permission

```lua
vh.on_frame(function()
  if vh.shown("speed") then return end          -- the player has a speedometer already
  vh.draw_text("52", 0.9, 0.9, 0.04, 0xFFFFFFFF, 2)
end)
```

### <a id="vhhotkey"></a>`vh.hotkey`

`fn()` when the key with this name is pressed while the menu is closed; `nil` in place of the function takes it off. Better use `page:key`, so that the player can change it

`vh.hotkey(key name, fn or nil)`

Since 1.0 · no permission

- A number in place of a name is an error. Better use page:key: the player can change that one.

```lua
vh.hotkey("F11", function() vh.notify("F11") end)
vh.hotkey("F11", nil)
```

### <a id="vhkey_code"></a>`vh.key_code`

the Windows number of the key with this name, `nil` when there is none of this name

`vh.key_code(key name)` -> `integer or nil`

Since 1.0 · no permission

```lua
vh.log(vh.key_code("F11"))        -- 122
vh.log(vh.key_code("NO_KEY"))     -- nil
```

### <a id="vhkey_down"></a>`vh.key_down`

is it held down right now? The name, or the number `vh.key_code` gave

`vh.key_down(key name or code)` -> `bool`

Since 1.0 · no permission

```lua
vh.every(100, function() if vh.key_down("SPACE") then vh.log("held") end end)
```

## Settings and bundles

### <a id="vhsettings"></a>`vh.settings`

a page of settings, drawn by the menu and kept for you. The table always has what the player chose

`vh.settings({settings, [title], [changed]})` -> `table id -> value, page`

Since 1.1 · no permission

- What is wrong in the list is an error that names the entry. A kept value that no longer fits (another range, an option that is gone) becomes the default.

```lua
local cfg = vh.settings{
  {label = "Work"},
  {id = "pay", label = "Pay", min = 50, max = 500, step = 50, default = 200, unit = "$"},
  {id = "who", label = "Who calls", options = {{"any", "Everybody"}, {"friends", "Only friends"}}},
  {id = "loud", label = "Ring", default = true, help = "A tone with each call."},
  {id = "tone", label = "Which tone", options = {"short", "long"}, when = "loud"},
  changed = function(id, value) vh.log(id, value) end,
}
if cfg.loud then vh.log("rings " .. cfg.tone) end
```

### <a id="vhbundle"></a>`vh.bundle`

a mod in [parts](lua-api.md#bundles-one-mod-in-parts), each with its own switch

`vh.bundle({parts, [title], [top], [changed]})` -> `{running, switch, page}`

Since 1.1 · no permission

- A part whose folder is missing is left out, and the log says so. A mod has one bundle.

```lua
vh.bundle{title = "Harbour",
  {area = "Work"},
  {id = "fishing", name = "Fishing", on = true, about = "Catch something and sell it."},
  {id = "ferry", name = "Ferry", about = "Take people across."},
}
```

## Files, JSON, storage

### <a id="vhread_file"></a>`vh.read_file`

a file in the mod's folder, also `"data/list.txt"`, up to three folders deep. `nil` when it is not there or larger than 4 MiB; `nil` and the reason when another program holds it: then do not write over it

`vh.read_file(path)` -> `text; or nil, why or nil`

Since 1.0 · permission `files`

- nil and a reason: the file is there, but held by another program. Do not write over it then.

```lua
local text, why = vh.read_file("list.txt")
if text then vh.log(#text) elseif why then vh.log("later: " .. why) else vh.log("there is none yet") end
```

### <a id="vhwrite_file"></a>`vh.write_file`

writes a file directly into the mod's folder, never into a folder in it: whole or not at all, at most 4 MiB. When it cannot be written, that is an error. So is a new file when 256 files lie in the folder already, and a text while 16 MiB of the mod still wait for the disk

`vh.write_file(name, text)`

Since 1.0 · permission `files`

- A name that is not allowed, or a file that cannot be written, is an error.

```lua
vh.write_file("list.txt", "first line\n")
```

### <a id="vhjsonencode"></a>`vh.json.encode`

a value as JSON

`vh.json.encode(value)` -> `text`

Since 1.0 · no permission

```lua
vh.log(vh.json.encode({name = "Marlin", seats = 4}))
```

### <a id="vhjsondecode"></a>`vh.json.decode`

and back

`vh.json.decode(text)` -> `value; or nil, why`

Since 1.0 · no permission

```lua
local boat, why = vh.json.decode('{"name": "Marlin"}')
vh.log(boat and boat.name or "not readable: " .. why)
```

### <a id="vhstoreget"></a>`vh.store.get`

what is stored, else the default. A table is **the stored one itself**, not a copy: when you change it, call `vh.store.set` to have it written

`vh.store.get(key, [default])` -> `value or default`

Since 1.0 · no permission

```lua
local times = vh.store.get("times", 0)
vh.log(times)
```

### <a id="vhstoreset"></a>`vh.store.set`

keeps numbers, texts, true and false, and tables of them, at most 2 MiB. `nil` deletes

`vh.store.set(key, value)`

Since 1.0 · no permission

- Functions, entities and tables with mixed keys are an error.

```lua
vh.store.set("times", vh.store.get("times", 0) + 1)
```

### <a id="vhstoredelete"></a>`vh.store.delete`

takes a key out

`vh.store.delete(key)`

Since 1.0 · no permission

```lua
vh.store.delete("times")
```

### <a id="vhstorekeys"></a>`vh.store.keys`

all keys, sorted

`vh.store.keys()` -> `list of texts`

Since 1.0 · no permission

```lua
for _, key in ipairs(vh.store.keys()) do vh.log(key) end
```

### <a id="vhstoreclear"></a>`vh.store.clear`

empties it

`vh.store.clear()`

Since 1.0 · no permission

- It empties what the player has reached: ask first, with vh.decide.

```lua
vh.store.clear()
```

### <a id="vhsave_state"></a>`vh.save_state`

which save of the game the stores belong to now, see below. `nil`: it is not clear yet

`vh.save_state()` -> `{matched, older, asked, day, from, on} or nil`

Since 1.1 · no permission

- nil means that it is not clear yet, not that there is no save. The event save_loaded brings the same table after each load.

```lua
local save = vh.save_state()
if save then vh.log("the stores belong to " .. save.from .. ", day " .. tostring(save.day)) end
```

## Notes, questions, the phone

### <a id="vhnote"></a>`vh.note`

a note in the corner. `kind`: `info`, `alarm`, `error` or `receipt`; `amount` stands on the right (`"$150"`); `seconds` 0 or left out: by the length of the text; more than 10 (a warning: 12) counts as that. `background = true` in the table: nothing the player has to see now, so with *Amount of messages* on Normal or Little it is only kept in the list of past notes

`vh.note(text or {kind, title, text, amount, seconds})` -> `bool`

Since 1.0 · no permission

```lua
vh.note{kind = "receipt", title = "Harbour", text = "Two hours of parking", amount = "$8"}
```

### <a id="vhtask_line"></a>`vh.task_line`

a line at the top of the screen for a job that runs. `progress` 0 to 1 draws a bar, `warn` turns the middle amber. **Tell it again at least twice a second** (from `vh.every(500, ...)` or each frame): a second after the last time it goes by itself, so a 1000 ms timer makes it blink. `vh.task_line(id)` takes it away

`vh.task_line(id, [{left, mid, right, progress, warn}])`

Since 1.0 · no permission

- It goes by itself after a second: tell it again from vh.every.

```lua
vh.every(500, function() vh.task_line("ferry", {left = "Take them across", mid = "3 min", right = "$80", progress = 0.4}) end)
```

### <a id="vhprompt"></a>`vh.prompt`

one key for something in the world: shown while the player is within `radius` metres (2.5) of the place `at` or of the entity. `on_use()` each time; the prompt stays until `vh.note_close`

`vh.prompt({text, price, at or entity, radius, on_use})` -> `id or nil`

Since 1.0 · no permission

- on_use runs each time. Close it yourself when it is used up.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local id
id = vh.prompt{text = "Buy a ticket", price = "$5", at = at, on_use = function()
  vh.note_close(id)
  vh.notify("One ticket")
end}
```

### <a id="vhtalk"></a>`vh.talk`

somebody asks, up to nine answers. The panel stands beside `ped`; `level` 1 to 5 shows how they feel about you. `game = true` (in testing): below your answers stand the game's own two, for a talk with anybody of the street; never beside somebody a mod made or took over

`vh.talk({text, name, side, level, options, ped, seconds, game, on_answer})` -> `id or nil`

Since 1.0 · no permission

- Only the id you wait for is a yes. nil comes with a reason: closed, timeout, gone, scene, unseen, read.

```lua
vh.talk{name = "Seller", text = "Fresh oranges!", options = {{id = "buy", text = "Two, please", right = "$4"}, {id = "no", text = "No, thanks"}},
  on_answer = function(id) if id == "buy" then vh.notify("Two oranges") end end}
```

### <a id="vhcall"></a>`vh.call`

yes or no while the game goes on. The answers are `"yes"` and `"no"`; without `seconds` it waits for 20 s

`vh.call({text, name, yes, no, ped, seconds, on_answer})` -> `id or nil`

Since 1.0 · no permission

```lua
vh.call{name = "Harbour", text = "Your boat is ready. Will you come?", yes = "On my way", no = "Tomorrow",
  on_answer = function(id) if id == "yes" then vh.notify("They wait at pier four") end end}
```

### <a id="vhdecide"></a>`vh.decide`

choose, then confirm. Up to six options; without any it is a yes or nothing. `facts = {{"Price", "$420"}, ...}`: up to six lines of a name and a value between the text and the choice

`vh.decide({title, text, note, options, confirm, cancel, seconds, on_answer})` -> `id or nil`

Since 1.0 · no permission

```lua
vh.decide{title = "Sell the boat", text = "You cannot get it back.", confirm = "Sell", cancel = "Keep it",
  options = {{id = "fast", text = "Now", right = "$900"}, {id = "slow", text = "Within a week", right = "$1,400"}},
  on_answer = function(id) if id then vh.log("sold: " .. id) end end}
```

### <a id="vhnote_close"></a>`vh.note_close`

takes a prompt or question of yours away. Its function is not called

`vh.note_close(id or nil)`

Since 1.0 · no permission

```lua
local id = vh.call{name = "Harbour", text = "Hello?", on_answer = function() end}
if id then vh.note_close(id) end
```

### <a id="vhnote_keys"></a>`vh.note_keys`

the keys the player has for them right now, as texts

`vh.note_keys()` -> `three texts`

Since 1.0 · no permission

```lua
local yes, no, use = vh.note_keys()
vh.log(yes, no, use)
```

### <a id="vhguide"></a>`vh.guide`

plays texts one after the other on a card; without steps those of `guide.txt`

`vh.guide([steps], [title])` -> `bool`

Since 1.0 · no permission

```lua
vh.guide({"Go to the *harbour*.", "Talk to somebody there."}, "Fishing")
```

### <a id="vhhudhint"></a>`vh.hud.hint`

a hint with a headline: a note of the menu, or the game's own hint box when the player has chosen that (ME > View > *Hints of VINCO and its mods*). This one and the next two take texts of 1 to 255 bytes and up to 60 s; more is an error

`vh.hud.hint(body, [title], [seconds = 8])` -> `id or nil`

Since 1.0 · no permission

- A text of more than 255 bytes is an error here, it is not cut.

```lua
vh.hud.hint("Press the key again to stop.", "Fishing", 5)
```

### <a id="vhhudtip"></a>`vh.hud.tip`

a tip, shown the same way

`vh.hud.tip(text, [seconds = 7.5])` -> `id or nil`

Since 1.0 · no permission

```lua
vh.hud.tip("Fish bite better at dawn")
```

### <a id="vhhudtoast"></a>`vh.hud.toast`

a short message, shown the same way

`vh.hud.toast(text, [seconds = 5])` -> `id or nil`

Since 1.0 · no permission

```lua
vh.hud.toast("Caught one")
```

### <a id="vhhudclear"></a>`vh.hud.clear`

takes a hint down early

`vh.hud.clear(id)`

Since 1.0 · no permission

```lua
local id = vh.hud.hint("Hold still")
if id then vh.hud.clear(id) end
```

### <a id="vhmeter"></a>`vh.meter`

a bar in the widget *Mod meters*. `id` and `label` have 1 to 23 bytes, `value` is 0 to 1; anything else **is an error, it is not cut**. The icon: `none`, `food`, `drink` or `sleep`. Six bars for all mods together; false when there is no room. `vh.meter(id)` takes it away

`vh.meter(id, [label, value, [icon = "none"]])` -> `bool`

Since 1.0 · no permission

- A value outside 0 to 1 or a longer name is an error.

```lua
if not vh.meter("bait", "Bait", 0.6) then vh.log("no room for another bar") end
vh.meter("bait")
```

### <a id="vhdim"></a>`vh.dim`

darkens the game, 0 to 1, within `ms`, with a caption of up to 120 bytes. It lifts by itself 30 s after the last call and when the mod ends

`vh.dim(alpha, [ms = 500], [caption])`

Since 1.0 · no permission

```lua
vh.dim(1, 400, "Two hours later")
vh.after(2000, function() vh.dim(0, 400) end)
```

### <a id="vhphone_app"></a>`vh.phone_app`

an app on the player's phone, beside the game's. `id` up to 40 bytes, `name` up to 24, both are cut. False when the phone has no room left. The same `id` again takes the place of the old one

`vh.phone_app({id, name, icon, colour, view})` -> `bool`

Since 1.0 · no permission

- False when the phone has no room left.

```lua
vh.phone_app{id = "harbour", name = "Harbour", icon = "globe", colour = 0x2D7DD2, view = function(path)
  return {title = "Harbour", {text = "Boats", right = "3"}, {kind = "button", text = "Call them", on = function() vh.notify("It rings") end}}
end}
```

### <a id="vhphone_remove"></a>`vh.phone_remove`

takes it away

`vh.phone_remove(id)`

Since 1.0 · no permission

```lua
vh.phone_remove("harbour")
```

### <a id="vhphone_badge"></a>`vh.phone_badge`

the number on its tile, 0 to 99

`vh.phone_badge(id, n)`

Since 1.0 · no permission

```lua
vh.phone_app{id = "harbour", name = "Harbour", view = function() return {title = "Harbour"} end}
vh.phone_badge("harbour", 2)
```

### <a id="vhphone_open"></a>`vh.phone_open`

goes to a page of your app, only while the apps are open

`vh.phone_open(id, [path])` -> `bool`

Since 1.0 · no permission

- False while the apps on the phone are not open.

```lua
vh.phone_app{id = "harbour", name = "Harbour", view = function() return {title = "Harbour"} end}
if not vh.phone_open("harbour") then vh.log("the phone is away") end
```

### <a id="vhphone_call"></a>`vh.phone_call`

somebody rings on the glass of the open phone: one to four `options` as in `vh.talk`, and a button to hang up. `on_answer(id, why)`, without an id when it was hung up (`"closed"`) or nobody answered (`"timeout"`). nil while the phone is away: then ask with `vh.call` or `vh.decide`. `vh.note_close(id)` ends it

`vh.phone_call({name, icon, text, options, seconds, on_answer})` -> `id or nil`

Since 1.1 · no permission

- nil while the phone is away. An id does not mean that somebody answers: on_answer hears it.

```lua
local spec = {name = "Harbour", icon = "call", text = "Your boat is ready. Shall we bring it?", options = {{id = "yes", text = "Yes, please"}, {id = "no", text = "Not today"}}, seconds = 30,
  on_answer = function(id, why) vh.log(id or why) end}
if not vh.phone_call(spec) then vh.log("the phone is away: ask with vh.call") end
```

## Screens

### <a id="vhgame_screens"></a>`vh.game_screens`

the full screens of the game that are open now, by name; `nil` while it cannot tell

`vh.game_screens()` -> `list of texts or nil`

Since 1.1 · no permission

- nil means that the game cannot be asked right now, not that no screen is open.

```lua
local open = vh.game_screens()
if open then vh.log("open: " .. table.concat(open, ", ")) end
```

### <a id="vhscreen"></a>`vh.screen`

makes a screen and gives its key; nothing opens yet. The same `id` again takes the place of the old one. Nil when there is no room left

`vh.screen({id, name, look, window, question, place, over, icon, colour, view, on_close, act, hidden})` -> `text or nil`

Since 1.1 · no permission

- Nothing opens yet: keep the key and call vh.screen_open. nil when there is no room left.

```lua
local stall = vh.screen{id = "stall", name = "Fruit stall", look = "shelf", icon = "bag", view = function()
  return {title = "Fruit", {kind = "button", text = "Mango", price = 3, on = function() vh.notify("One mango") end}}
end}
vh.log("the key of the screen: " .. tostring(stall))
```

### <a id="vhscreen_open"></a>`vh.screen_open`

opens it on this page. When it is open already, it turns to that page; closed and opened in the same moment, it stays and `on_close` is not called. False with the reason in words when it may not

`vh.screen_open(key, [path])` -> `bool, why`

Since 1.1 · no permission

- It may be refused, in a mission or with the police behind you: then the answer is false and the reason in words.

```lua
local board = vh.screen{id = "board", name = "Board", look = "counter", view = function() return {title = "Today", "Nothing new"} end}
local ok, why = vh.screen_open(board)
if not ok then vh.log("the board stays closed: " .. tostring(why)) end
```

### <a id="vhscreen_close"></a>`vh.screen_close`

closes it, as if the player had left it

`vh.screen_close(key)`

Since 1.1 · no permission

- It closes the game's own screen underneath as well, as if the player had left. Your on_close is called.

```lua
local till = vh.screen{id = "till", name = "Till", look = "machine", view = function() return {title = "Till"} end, on_close = function(why) vh.log("closed: " .. why) end}
vh.screen_close(till)
```

### <a id="vhscreen_refresh"></a>`vh.screen_refresh`

asks `view` again now instead of at the next second

`vh.screen_refresh(key)`

Since 1.1 · no permission

```lua
local count = 0
local counter = vh.screen{id = "counter", name = "Counter", look = "machine", view = function() return {title = "Counted: " .. count} end}
count = count + 1
vh.screen_refresh(counter)
```

## The world, people, money

### <a id="vhdelete"></a>`vh.delete`

deletes something **this mod** made, at once

`vh.delete(entity)` -> `bool`

Since 1.0 · permission `spawn`

- Only what this mod made. False when it is gone already.

```lua
local near = vh.nearby_vehicles()[1]
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local car = near and vh.spawn_vehicle(vh.model_key(near), {x = at.x + 4, y = at.y, z = at.z})
if car then vh.delete(car) end
```

### <a id="vhrelease"></a>`vh.release`

you are done with something you made: the menu deletes it when nobody looks. Better than `vh.delete` for everything the player sees. Somebody you adopted (`vh.adopt`) is the game's own again instead, and never deleted. A no says why: `"not yours"`, `"gone"`

`vh.release(entity)` -> `true; or false, why`

Since 1.0 · permission `spawn`

- From interface 1.1 on a no comes with a second answer that says why. 1.0 gives only false.

```lua
local near = vh.nearby_vehicles()[1]
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local car = near and vh.spawn_vehicle(vh.model_key(near), {x = at.x + 4, y = at.y, z = at.z})
vh.on_stop(function() if car then vh.release(car) end end)
```

### <a id="vhtake_back"></a>`vh.take_back`

something **this mod** released and that still waits is yours again: `vh.delete` and `vh.release` take it once more (in testing: not seen in the game). A no says why: `"not yours"`, `"gone"`

`vh.take_back(entity)` -> `true; or false, why`

Since 1.1 · permission `spawn`

- Only what this mod released itself, and only while it still waits: false, "gone" once the menu has removed it.

```lua
local near = vh.nearby_vehicles()[1]
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local boat = near and vh.spawn_vehicle(vh.model_key(near), {x = at.x + 4, y = at.y, z = at.z})
if boat and vh.release(boat) then vh.log(vh.take_back(boat)) end
```

### <a id="vhadopt"></a>`vh.adopt`

somebody or something of the street is yours for a while: the game does not tidy it away (in testing: not seen in the game). Never you, anybody of the story or held by a mission, or what another mod holds; at most 64 at a time. `vh.release` gives it back to the game, and the menu does when your mod ends, however it ends. It answers at once. A no says why: `"gone"`, `"you"`, `"story"`, `"mission"`, `"taken"`, `"full"`, `"refused"`. `vh.native("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", entity, true, true)` on something you did not make goes the same way, without an answer

`vh.adopt(entity)` -> `true; or false, why`

Since 1.1 · permission `natives`

- The second answer says why not: "story" and "mission" mean leave them alone, "taken" that another mod holds them.
- What you adopted cannot be deleted with vh.delete. vh.release gives it back to the game.

```lua
local ped = vh.nearby_people()[1]
local ok, why = vh.adopt(ped)
if ok then vh.after(5000, function() vh.release(ped) end) else vh.log("not adopted: " .. tostring(why)) end
```

### <a id="vhthrow"></a>`vh.throw`

pushes it with this speed in m/s, at most 80. Never the player, their car, people in vehicles, anybody of the story or of a mission, or a car one of them sits in (the story: in testing). A no says why in a word: `"gone"`, `"yours"`, `"story"`, `"guard"`, `"seated"`, `"animal"`, `"dead"`, `"object"`, `"far"` (they only run away), `"busy"`

`vh.throw(entity, vx, vy, vz)` -> `true; or false, why`

Since 1.0 · permission `natives`

- The second answer says why not, in a word.

```lua
local car = vh.nearby_vehicles()[1]
if car then vh.throw(car, 0, 0, 5) end
```

### <a id="vhaimed_entity"></a>`vh.aimed_entity`

what the player aims at, or did within that many ms

`vh.aimed_entity([within = 0])` -> `entity or nil`

Since 1.0 · no permission

```lua
local target = vh.aimed_entity(500)
vh.log(target and tostring(target) or "aims at nobody")
```

### <a id="vhnearby_people"></a>`vh.nearby_people`

living people around the player, the nearest first: 60 m and 24 when left out, at most 120 m and 48. Never the player or the other main character

`vh.nearby_people([radius = 60], [max = 24])` -> `list of entities`

Since 1.0 · no permission

```lua
for _, ped in ipairs(vh.nearby_people(20, 5)) do
  if not vh.story_person(ped) then vh.log(tostring(ped)) end
end
```

### <a id="vhnearby_vehicles"></a>`vh.nearby_vehicles`

the same for vehicles, 60 m and 16 when left out, at most 120 m and 32. In dense traffic it is not complete: the game names only the cars nearest to you, and a few further ones come from the people around. So cars can be missing in the middle of a long list, and a place without one in it need not be free: `examples/parking` trusts the first 16

`vh.nearby_vehicles([radius = 60], [max = 16])` -> `list of entities`

Since 1.0 · no permission

```lua
vh.log(#vh.nearby_vehicles(30) .. " cars near you")
```

### <a id="vhray"></a>`vh.ray`

the first thing on the straight line between two places: `{x, y, z, nx, ny, nz, far, entity}`. `nx`, `ny`, `nz` say which way the surface looks, so `nz` near 1 is a floor; `far` is in metres from the start; `entity` is missing for houses and the ground. Options: `ignore`, one entity it passes through, and `what`: `"all"`, or `"world"`, `"things"` and `"vehicles"` with a `+` between. `nil`: nothing in the way, or that place is not loaded. It costs more than most calls: one or two a picture, and only while you need it (in testing)

`vh.ray(from, to, [{ignore, what = "all"}])` -> `{x, y, z, nx, ny, nz, far, entity} or nil`

Since 1.1 · permission `look`

- It costs more than most calls: one or two a picture. Nil also means that the place is not loaded yet. In testing: not seen in the game yet.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local floor = vh.ray(at, {x = at.x, y = at.y, z = at.z - 3}, {ignore = me, what = "world+things"})
if floor and floor.nz > 0.7 then vh.log("the floor is " .. floor.far .. " m below") end
```

### <a id="vhmodel_size"></a>`vh.model_size`

the lowest and the highest corner of a model, measured from its own middle: `high.z - low.z` is its height, and a thing stands on a floor when its middle is `-low.z` above it. `nil` for a model the game does not know. Ask once for each model and keep the answer (in testing)

`vh.model_size(key)` -> `vector, vector; or nil`

Since 1.1 · permission `look`

- Measured from the middle of the thing. Ask once for each model and keep the answer. In testing: not seen in the game yet.

```lua
local low, high
if car then low, high = vh.model_size(vh.model_key(car)) end
if low then vh.log("It is " .. high.y - low.y .. " m long") end
```

### <a id="vhwater_at"></a>`vh.water_at`

how high the water lies at this place, when the ground there is under it by more than 0.3 m. The height you give is about your own: the ground is looked for from 10 m over it to 60 m below. `nil`: no water, or only a puddle (in testing)

`vh.water_at(vector)` -> `height or nil`

Since 1.1 · permission `look`

- Several questions to the game in one call: ask it now and then, not in every picture. In testing: not seen in the game yet.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
if vh.has("water_at") and vh.water_at({x = at.x + 10, y = at.y, z = at.z}) then vh.log("there is water ten metres east of you") end
```

### <a id="vhroad_near"></a>`vh.road_near`

the nearest point of a road and its direction, **in degrees**. The game looks about 50 m far; with a reach in metres (200 at most) the menu looks round the point as well, for the middle of a big building. Leave it out when "no road here" is an answer you need

`vh.road_near(vector, [reach])` -> `vector, heading; or nil`

Since 1.0 · permission `look`

- The direction is in degrees: math.rad(heading) for vh.spawn_vehicle.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local road, heading = vh.road_near(at)
if road then vh.log(road.x, road.y, heading) end
```

### <a id="vhstreet"></a>`vh.street`

names, `nil` for each one there is none of

`vh.street(vector)` -> `road, crossing, area, region`

Since 1.0 · no permission

```lua
local road, _, area = vh.street(vh.native("ENTITY::GET_ENTITY_COORDS", me, true))
vh.log(road or "no street", area or "")
```

### <a id="vhgps_route"></a>`vh.gps_route`

points of the route to the player's waypoint, every `step` metres (8) up to `ahead` (120, at most 500): `{x, y, z, h, d, turn, lx, ly, pitch, to, id, goal}`; `h` in degrees, `d` metres along the way, `turn` the number of the turn symbol. For drawing on the road: `lx`, `ly` the same place on the side of the road you drive on (`z` is the ground there), `pitch` how steep it is in degrees, `to` metres to the next turn after it, `id` a number that stays with a place while the goal is the same, `goal` true at the end of the route

`vh.gps_route([ahead = 120], [step = 8])` -> `list or nil`

Since 1.0 · no permission

```lua
local route = vh.gps_route(200)
if route and route[1] then vh.log(#route .. " points") end
```

### <a id="vhdoors_near"></a>`vh.doors_near`

real doors, the nearest first: `{id, x, y, z, far, open, locked, lockable, fixed}`; 45 m when left out, at most 100

`vh.doors_near(x, y, z, [radius = 45])` -> `list or nil`

Since 1.0 · no permission

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
for _, door in ipairs(vh.doors_near(at.x, at.y, at.z, 20) or {}) do vh.log(door.id, door.locked) end
```

### <a id="vhdoor_lock"></a>`vh.door_lock`

locks or opens a door you know from `vh.doors_near`. `any`: also one the game never opens by itself (`fixed`) or one without a lock. The answer says that the order was given

`vh.door_lock(id, bool, [any])` -> `ok, message`

Since 1.0 · permission `natives`

- Give the door back in vh.on_stop.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local door = (vh.doors_near(at.x, at.y, at.z, 10) or {})[1]
if door then
  vh.door_lock(door.id, true)
  vh.on_stop(function() vh.door_lock(door.id, door.locked) end)
end
```

### <a id="vhplaces_near"></a>`vh.places_near`

the places of the game (shops, flats, motels, halls), the nearest first: `{id, x, y, z, far, shut, hidden, known}`; 60 m when left out, at most 300. `shut`: the story keeps this place closed, whatever lock its doors have

`vh.places_near(x, y, z, [radius = 60])` -> `list or nil`

Since 1.1 · no permission

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
for _, place in ipairs(vh.places_near(at.x, at.y, at.z, 40) or {}) do vh.log(place.id, place.shut) end
```

### <a id="vhplace_open"></a>`vh.place_open`

opens or shuts a place you know from `vh.places_near`. The answer says that the order was given. The game may keep it in the save: give it back in `vh.on_stop`

`vh.place_open(id, bool)` -> `ok, message`

Since 1.1 · permission `natives`

- Shut the place again in vh.on_stop.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local place = (vh.places_near(at.x, at.y, at.z, 30) or {})[1]
if place and place.shut then
  vh.place_open(place.id, true)
  vh.on_stop(function() vh.place_open(place.id, false) end)
end
```

### <a id="vhhazard_lights"></a>`vh.hazard_lights`

the hazard lights of a vehicle, on when left out. The message is `light` (the car's own hazard light), `turns` (it has none, so left and right take turns) or `off`. They stay on when you get out, and go off with your mod; eight vehicles at most. Switch them off before you set an indicator

`vh.hazard_lights(entity, [on = true])` -> `ok, message`

Since 1.1 · permission `natives`

- The second answer is "light" (the car's own hazard light) or "turns" (left and right one after the other), and only then the reason of a no.

```lua
local car = vh.native("PED::GET_VEHICLE_PED_IS_USING", me, false)
if car then vh.hazard_lights(car, true) end
```

### <a id="vhhorn"></a>`vh.horn`

sounds the horn of a vehicle: `short` (when left out), `twice` or `long` (a second and a half). It ends by itself, also when the vehicle goes, the player gets out of it or your mod is switched off. A police siren is not touched

`vh.horn(entity, [how = "short"])` -> `ok, message`

Since 1.1 · permission `natives`

- The answer says that the horn was asked for. The game does not tell whether it sounds, and may keep the horn of an empty car silent.

```lua
local car = vh.native("PED::GET_VEHICLE_PED_IS_USING", me, false)
if car then vh.horn(car, "twice") end
```

### <a id="vhcar_mine"></a>`vh.car_mine`

this vehicle is the car `id` of your mod. When the player has *Pictures of your cars* on, the menu then takes a picture of it as the player walks away from it. `id`: 1 to 60 characters that stay the same for this one car

`vh.car_mine(entity, text)` -> `ok, message`

Since 1.1 · no permission

- Say it each time you have made or found the vehicle again. The word is the same for this one car for ever, also in another save: keep a random one with it.

```lua
local car = vh.native("PED::GET_VEHICLE_PED_IS_USING", me, false)
if car then vh.car_mine(car, "7f3a-1") end
```

### <a id="vhcar_picture"></a>`vh.car_picture`

what to put into `picture` of a page for that car: its own picture. `nil` while there is none

`vh.car_picture(text)` -> `text or nil`

Since 1.1 · no permission

- nil until the player has walked away from the car once, and while the player has the pictures switched off: show the picture of the model then.

```lua
local picture = vh.car_picture("7f3a-1") or "sfb1000"
vh.log(picture)
```

### <a id="vhface_picture"></a>`vh.face_picture`

the picture of `"lucia"` or `"jason"` for the `face` of a card: `"there"`, `"none"` or `"busy"`, and why the last try gave none. `what`: `"take"` or `"delete"`. For `"take"` your mod sets the scene: a camera in front of the face, so near that the head fills half the height, soft light and a plain wall behind it. The menu puts itself and the phone away, waits up to 15 s until nothing lies over the head, copies that piece and looks at it: a ground that is not plain, a dark or a moved picture is thrown away and the old one stays. Take one only after the player pressed something. It stays on this PC, and no mod gets the picture (in testing)

`vh.face_picture(who, [what])` -> `text, why`

Since 1.1 · permission `natives`

- Only after the player pressed something. Set the scene first (camera, light, a plain wall behind them), then "take", then ask again now and then until it is no longer "busy". The picture stays on this PC and the mod never gets it: write the same name into `face` of a card. In testing: not seen in the game yet.

```lua
local is, why = vh.face_picture("lucia")
vh.log(is, why)
```

### <a id="vhpaint_colour"></a>`vh.paint_colour`

the colour behind the number of a paint, as `0xRRGGBB` (in testing). The number is the part in the place `paint1_colour` of a vehicle, also of one from the traffic. `nil`: no paint, or the game names no colour for it. Ask once for each number and keep the answer

`vh.paint_colour(part id)` -> `integer or nil`

Since 1.1 · permission `look`

- The colour of the paint alone. A wrap, rust and dirt are not in it, and under some kinds of paint the car may look silver all the same.

```lua
local car = vh.nearby_vehicles()[1]
local paint = car and vh.native("_UNNAMED::_GET_VEHICLE_CUSTOMIZATION_VALUE_BY_KEY", car, vh.joaat("paint1_colour"))
local colour = paint and paint > 0 and vh.paint_colour(paint)
vh.log(colour and string.format("#%06X", colour) or "not known")
```

### <a id="vhweapon"></a>`vh.weapon`

the weapon in the hand

`vh.weapon(ped)` -> `hash or nil`

Since 1.0 · permission `look`

```lua
vh.log(vh.weapon(me) == vh.joaat("weapon_unarmed") and "bare hands" or "armed")
```

### <a id="vhhit_bone"></a>`vh.hit_bone`

where somebody was hit last: the hash of the bone's name

`vh.hit_bone(ped)` -> `hash or nil`

Since 1.0 · no permission

```lua
vh.log(vh.hit_bone(me) or "never hit")
```

### <a id="vhwears"></a>`vh.wears`

the pieces of clothing

`vh.wears(ped)` -> `list of hashes or nil`

Since 1.0 · permission `look`

```lua
vh.log(#(vh.wears(me) or {}) .. " pieces")
```

### <a id="vhoutfit"></a>`vh.outfit`

what they add up to: `pieces`, `known`, `warm` (0 to about 1), `jacket`, `mask`, `uniform` (`police`, `tactical`, `military`, `fire`, `ranger`, `guard` or missing)

`vh.outfit(ped)` -> `{pieces, known, warm, jacket, mask, uniform} or nil`

Since 1.0 · permission `look`

```lua
local outfit = vh.outfit(me)
if outfit and outfit.uniform == "police" then vh.log("dressed as an officer") end
```

### <a id="vhwear_uniform"></a>`vh.wear_uniform`

the player puts on a uniform, only the clothes: `police` (when left out), `tactical`, `military`, `fire`, `ranger` or `guard`. It takes a few seconds. No, when one is on already. A message that begins with `busy` means: ask again in a moment. Nothing of it gets into the save, and after a load the player wears their own clothes

`vh.wear_uniform([job = "police"])` -> `ok, message`

Since 1.1 · permission `natives`

- Take it off again in vh.on_stop.

```lua
local ok, why = vh.wear_uniform("fire")
if not ok then vh.notify("No uniform: " .. why) end
vh.on_stop(function() vh.wear_own() end)
```

### <a id="vhwear_own"></a>`vh.wear_own`

takes that uniform off again. Never one the player chose in the menu. Do it in `vh.on_stop` as well. Should the answer there be `busy`, the menu takes the uniform off for you once your mod is off (in testing)

`vh.wear_own()` -> `ok, message`

Since 1.1 · permission `natives`

```lua
vh.wear_own()
```

### <a id="vhstory_person"></a>`vh.story_person`

somebody of the story, a mission or an event: leave them alone. The game holds a mod's people the same way, so they count too; `who` is then `"mod"`. `"now"`: a script of the game holds them, or an event of the game wants something of them at this moment (in testing): if they were yours, let go without ending what they do

`vh.story_person(ped)` -> `bool`

Since 1.0 · no permission

```lua
local ped = vh.nearby_people()[1]
if ped and vh.story_person(ped) then vh.log("leave them alone") end
```

### <a id="vhsay"></a>`vh.say`

a line of the game's own voice. `line`: a short name from `vh.lines`, a name of the game's, or its number. True means that the game took it; a voice that does not have the line says the nearest one in meaning, or nothing

`vh.say(ped, line, [take = -1])` -> `true; or false, why`

Since 1.0 · permission `natives`

- True says that the game took the line, not that this voice has it.

```lua
local ped = vh.nearby_people()[1]
if ped then vh.say(ped, "greet") end
```

### <a id="vhspeaking"></a>`vh.speaking`

does somebody speak now, and which line

`vh.speaking(ped)` -> `false; or true, number, name or nil`

Since 1.0 · permission `look`

```lua
local ped = vh.nearby_people()[1]
if ped and not vh.speaking(ped) then vh.say(ped, "greet") end
```

### <a id="vhlast_line"></a>`vh.last_line`

what they said last

`vh.last_line(ped)` -> `number, name or nil; or nil`

Since 1.0 · permission `look`

```lua
local ped = vh.nearby_people()[1]
local number, name = nil, nil
if ped then number, name = vh.last_line(ped) end
vh.log(name or number or "nothing yet")
```

### <a id="vhhush"></a>`vh.hush`

ends such a line, never one of the story

`vh.hush(ped)` -> `bool`

Since 1.0 · permission `natives`

```lua
local ped = vh.nearby_people()[1]
if ped then vh.hush(ped) end
```

### <a id="vhlines"></a>`vh.lines`

all short names: `{say, name, number, heard}`; `heard`: somebody has heard it in this game

`vh.lines()` -> `list of {say, name, number, heard}`

Since 1.0 · no permission

```lua
for i, line in ipairs(vh.lines()) do if i <= 3 then vh.log(line.say, line.heard) end end
```

### <a id="vhcash"></a>`vh.cash`

the wallet

`vh.cash()` -> `dollars or nil`

Since 1.0 · no permission

- nil while the game does not tell, for example during a load. That is not 0.

```lua
local money = vh.cash()
if money and money >= 50 then vh.log("enough") end
```

### <a id="vhbank"></a>`vh.bank`

the account

`vh.bank()` -> `dollars or nil`

Since 1.0 · no permission

```lua
vh.log(vh.bank() or "not known now")
```

### <a id="vhcash_add"></a>`vh.cash_add`

1 to 5,000 in, 1 to 20,000 out. `why`: what it is for, in a few words, for the account book below. What no longer fits into the wallet ($20,000) goes into the account, as a second entry in the account book; `vh.cash_add` refuses when the wallet is full already. When the account does not take the rest, nothing is booked and the answer is `false` with the reason: what the wallet had taken is taken out again (in testing)

`vh.cash_add(amount, [why])` -> `ok, message`

Since 1.0 · permission `cash`

- An amount outside the limits is an error; a booking that did not work is an answer: look at it.

```lua
local ok, why = vh.cash_add(150, "Courier job")
if not ok then vh.notify("Not paid: " .. why) end
```

### <a id="vhcash_take"></a>`vh.cash_take`

1 to 5,000 in, 1 to 20,000 out. `why`: what it is for, in a few words, for the account book below. What no longer fits into the wallet ($20,000) goes into the account, as a second entry in the account book; `vh.cash_add` refuses when the wallet is full already. When the account does not take the rest, nothing is booked and the answer is `false` with the reason: what the wallet had taken is taken out again (in testing)

`vh.cash_take(amount, [why])` -> `ok, message`

Since 1.0 · permission `cash`

```lua
local paid, why = vh.cash_take(5, "Bus ticket")
if paid then vh.notify("One ticket") else vh.notify("Not paid: " .. why) end
```

### <a id="vhbank_add"></a>`vh.bank_add`

1 to 2,000,000, booked a moment later

`vh.bank_add(amount, [why])` -> `ok, message`

Since 1.0 · permission `cash`

```lua
local ok, why = vh.bank_add(2500)
if not ok then vh.log(why) end
```

### <a id="vhbank_take"></a>`vh.bank_take`

1 to 2,000,000, booked a moment later

`vh.bank_take(amount, [why])` -> `ok, message`

Since 1.0 · permission `cash`

- True says that the booking was accepted. It is on the account a moment later.

```lua
local ok, why = vh.bank_take(100)
if not ok then vh.log(why) end
```

### <a id="vhledger"></a>`vh.ledger`

what all mods have booked, the newest first, and the sums of it ([the account book](lua-api.md#the-account-book))

`vh.ledger([{since, to, from, pot, who, max}])` -> `list, sums`

Since 1.1 · permission `cash`

- The list holds the newest entries, at most as many as you ask for. The second answer adds up all that fit.

```lua
local list, sums = vh.ledger{pot = "cash", max = 5}
for _, e in ipairs(list) do vh.log(e.mod, e.sum, e.why) end
vh.log("all mods together: " .. sums.cash)
```

### <a id="vhledger_note"></a>`vh.ledger_note`

a note in the account book in the pot `"tied"` or `"unexplained"`. No money moves

`vh.ledger_note("tied" or "unexplained", sum, [why])` -> `id or nil`

Since 1.1 · permission `cash`

- It is a note and moves no money. For a booking the menu writes the entry itself.

```lua
vh.ledger_note("tied", 500, "Bail")
vh.ledger_note("tied", -500, "Bail")
```

### <a id="vhgive_item"></a>`vh.give_item`

1 to 10 things into the bag or out of it

`vh.give_item(hash, [count = 1])` -> `ok, message`

Since 1.0 · permission `bag`

```lua
local food = vh.goods("food")
if food and food[1] then vh.give_item(food[1].hash, 1) end
```

### <a id="vhtake_item"></a>`vh.take_item`

1 to 10 things into the bag or out of it

`vh.take_item(hash, [count = 1])` -> `ok, message`

Since 1.0 · permission `bag`

```lua
local food = vh.goods("food")
if food and food[1] and vh.take_item(food[1].hash) then vh.log("eaten: " .. food[1].name) end
```

### <a id="vhmission"></a>`vh.mission`

does a mission or an activity run? Leave the player alone then

`vh.mission()` -> `bool or nil`

Since 1.0 · no permission

- nil: it cannot tell. Treat that like a yes when you would disturb.

```lua
if vh.mission() == false then vh.log("free") end
```

### <a id="vhunits"></a>`vh.units`

`"imperial"` or `"metric"`, as the menu shows them

`vh.units()` -> `"imperial" or "metric"`

Since 1.0 · no permission

```lua
local metres = 1500
vh.log(vh.units() == "metric" and metres / 1000 .. " km" or string.format("%.1f mi", metres / 1609.34))
```

### <a id="vhscene"></a>`vh.scene`

the situation in one word, and how the player moves (see the event `scene`)

`vh.scene()` -> `text, text; or nil`

Since 1.0 · no permission

```lua
local now, way = vh.scene()
vh.log(now or "nothing special", way or "")
```

### <a id="vhspeedometer_cruise"></a>`vh.speedometer_cruise`

is the speedometer's own cruise control on?

`vh.speedometer_cruise()` -> `bool`

Since 1.0 · no permission

```lua
if vh.speedometer_cruise() then vh.log("the menu holds the speed") end
```

## Goods and weather

### <a id="vhgoods"></a>`vh.goods`

the game's own goods of one group: `{hash, name, kind}`. `name` is in the language of the game; `kind` is the heading a card, a film or an animal stands under, often empty

`vh.goods(group)` -> `list of {hash, name, kind}; or nil, why`

Since 1.0 · no permission

- nil, "reading" in the first moments after the start: wait for the event goods_changed. A word that is no group is an error.

```lua
local cards, why = vh.goods("cards")
vh.log(cards and #cards or why)
```

### <a id="vhweather"></a>`vh.weather`

the weather one sees: `{hash, name, next, next_name, part}`. The game blends from one kind to another and can stay at the end of that for long, so its own "previous weather" is often the old one. `next`, `next_name` and `part` (0 to 0.5, how far it is) are only there while another weather is coming. nil while it cannot be read

`vh.weather()` -> `{hash, name, next, next_name, part}; or nil`

Since 1.1 · no permission

```lua
local sky = vh.weather()
if sky and sky.next_name then vh.log(sky.next_name .. " is coming") end
```

### <a id="vhweather_name"></a>`vh.weather_name`

our English words for a kind of weather, `"Scattered clouds"`; `vh.translate` turns them into the player's language

`vh.weather_name(hash)` -> `text or nil`

Since 1.0 · no permission

```lua
vh.log(vh.weather_name(vh.joaat("RAIN")) or "no words for it")
```

## What you carry

### <a id="vhcarried"></a>`vh.carried`

what the player has on them, by the game's own count: `{hash, name, n, group, kind, about, weapon}`. `group` as in `vh.goods`. Of a gun `weapon` is `{class, calibre, mode, word, size, rounds, magazine, hand}`: `size` the magazine, `rounds` all it has, `magazine` what is in it now, `hand` whether it is in their hand. Money, clothes and parts of guns are not in it

`vh.carried()` -> `list of {hash, name, n, group, kind, about, weapon}; or nil, why`

Since 1.1 · no permission

- nil, "reading" in the first moments after the start. Ask now and then, not in every frame.

```lua
for _, c in ipairs(vh.carried() or {}) do vh.log(c.n .. " x " .. c.name) end
```

## Markers on the map

### <a id="vhmap_places"></a>`vh.map_places`

your places, a list for each `key`; a new list takes the place of the old one, `nil` or `{}` takes it away. Each entry: `{name, x, y, icon, colour, group, note, inside}`

`vh.map_places(key, places or nil)` -> `bool`

Since 1.1 · no permission

- Each call takes the place of the last list with this key. Give a list when it changes, not in every frame. False: more than 12,000 places of all mods together, or a version of the game whose map cannot be drawn on.

```lua
vh.map_places("stands", {{name = "Sal's Ice", x = 120, y = -340, icon = "cup", colour = "orange", group = "Ice cream", note = "usually open until 20:00", inside = false}})
vh.on_stop(function() vh.map_places("stands", nil) end)
```

### <a id="vhmarker_add"></a>`vh.marker_add`

styles: `waypoint` (when left out), `friendly`, `objective`, `safehouse`, `own` for a place the player marked (it looks like `objective`, and the nearest of them wait at the edge of the menu's own minimap), or the hash of one

`vh.marker_add(vector, [style = "waypoint"])` -> `id or nil`

Since 1.0 · no permission

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
local id = vh.marker_add(at, "objective")
if id then vh.after(5000, function() vh.marker_remove(id) end) end
```

### <a id="vhmarker_add_for"></a>`vh.marker_add_for`

follows somebody or something, and stays where it was when they are gone

`vh.marker_add_for(entity, [style = "waypoint"])` -> `id or nil`

Since 1.0 · no permission

```lua
local car = vh.nearby_vehicles()[1]
local id = car and vh.marker_add_for(car, "friendly")
if id then vh.log("marked") end
```

### <a id="vhmarker_remove"></a>`vh.marker_remove`

takes it off the map; false when it is not one of yours

`vh.marker_remove(id)` -> `bool`

Since 1.0 · no permission

```lua
local id = vh.marker_add({x = 0, y = 0, z = 0})
if id then vh.log(vh.marker_remove(id)) end
```

### <a id="vhmarker_colour"></a>`vh.marker_colour`

`red`, `green`, `light_blue`, `yellow`, `gold`, `orange`, `purple`, `pink`, `white`, `grey`, or the hash of a blip modifier; `nil` for the colour of the style. `false`: the colour is not on the marker

`vh.marker_colour(id, name or hash or nil)` -> `bool`

Since 1.0 · no permission

```lua
local id = vh.marker_add({x = 0, y = 0, z = 0})
if id then vh.marker_colour(id, "gold") end
```

### <a id="vhmarker_move"></a>`vh.marker_move`

puts it elsewhere; it follows nobody any more

`vh.marker_move(id, vector)` -> `bool`

Since 1.0 · no permission

```lua
local id = vh.marker_add({x = 0, y = 0, z = 0})
if id then vh.marker_move(id, {x = 100, y = 0, z = 0}) end
```

### <a id="vhmarker_name"></a>`vh.marker_name`

its name: a key of the game's own text table, or the hash of one. Free text is not possible

`vh.marker_name(id, text or hash)` -> `bool`

Since 1.0 · no permission

- A text of your own is not possible: the game shows only names it has. Take the key of one from its text table.

```lua
local id = vh.marker_add({x = 0, y = 0, z = 0})
if id then vh.marker_name(id, "KEY_OF_A_NAME") end
```

### <a id="vhmarker_scale"></a>`vh.marker_scale`

above 0, at most 10

`vh.marker_scale(id, size)` -> `bool`

Since 1.0 · no permission

```lua
local id = vh.marker_add({x = 0, y = 0, z = 0})
if id then vh.marker_scale(id, 1.5) end
```

### <a id="vhmarker_sprite"></a>`vh.marker_sprite`

its symbol, by the game's name, for example `"BLIP_EMOJI_FIRE"`, or the hash of one

`vh.marker_sprite(id, name or hash)` -> `bool`

Since 1.0 · no permission

```lua
local id = vh.marker_add({x = 0, y = 0, z = 0})
if id then vh.marker_sprite(id, "BLIP_EMOJI_FIRE") end
```

## Drawing

### <a id="vhworld_to_screen"></a>`vh.world_to_screen`

where a place of the world is on the screen; `nil` behind you

`vh.world_to_screen(x, y, z)` -> `sx, sy; or nil`

Since 1.0 · no permission

```lua
vh.on_frame(function()
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
  local x, y = vh.world_to_screen(at.x, at.y, at.z + 1)
  if x then vh.draw_text("You", x, y, 0.02, 0xFFFFFFFF, 1) end
end)
```

### <a id="vhdraw_over"></a>`vh.draw_over`

what this mod draws from here until the picture is done hangs over that place of the world: rectangles, texts, symbols and darts move with it sixty times a second, however fast the camera turns. Draw them where `vh.world_to_screen` says that place is. Without a place: from here on no longer. False: it is not on the screen

`vh.draw_over([x, y, z])` -> `bool`

Since 1.0 · no permission

```lua
vh.on_frame(function()
  local shop = {x = -2654.6, y = -3530.5, z = 14}
  local x, y = vh.world_to_screen(shop.x, shop.y, shop.z)
  if x and vh.draw_over(shop.x, shop.y, shop.z) then
    vh.draw_icon("bag", x, y, 0.03, 0xFFFFFFFF, 0x2EA66FFF)
    vh.draw_over()                                 -- the rest stands still on the screen
  end
end)
```

### <a id="vhdraw_as"></a>`vh.draw_as`

what this mod draws from here until the picture is done: `"display"`, `"marker"`, `"guide"`, `"threat"`, `"effect"` or `"warning"`

`vh.draw_as(kind)`

Since 1.0 · no permission

```lua
vh.on_frame(function()
  vh.draw_as("warning")
  vh.draw_text("The brakes are gone", 0.5, 0.2, 0.03, 0xEB5757FF, 1)
end)
```

### <a id="vhdraw_rect"></a>`vh.draw_rect`

a box, from its top left corner

`vh.draw_rect(x, y, w, h, rgba)`

Since 1.0 · no permission

```lua
vh.on_frame(function() vh.draw_rect(0.4, 0.05, 0.2, 0.01, 0x4FD1B5FF) end)
```

### <a id="vhdraw_text"></a>`vh.draw_text`

`align` 0 left, 1 middle, 2 right; 120 bytes

`vh.draw_text(text, x, y, size, rgba, [align = 0])`

Since 1.0 · no permission

```lua
vh.on_frame(function() vh.draw_text("12 of 20", 0.5, 0.07, 0.022, 0xFFFFFFFF, 1) end)
```

### <a id="vhdraw_icon"></a>`vh.draw_icon`

a symbol around this point, on a round plate if you give its colour; false for a name there is none of

`vh.draw_icon(name, x, y, size, rgba, [plate = 0])` -> `bool`

Since 1.0 · no permission

```lua
vh.on_frame(function() vh.draw_icon("anchor", 0.5, 0.5, 0.04, 0xFFFFFFFF, 0x101418C0) end)
```

### <a id="vhdraw_mark"></a>`vh.draw_mark`

a slim dart, turned clockwise from straight up, in degrees

`vh.draw_mark(x, y, size, angle, rgba)`

Since 1.0 · no permission

```lua
vh.on_frame(function() vh.draw_mark(0.5, 0.5, 0.03, 45, 0xF2C94CFF) end)
```

### <a id="vhdraw_arrow"></a>`vh.draw_arrow`

the arrow of the navigation, the same way

`vh.draw_arrow(x, y, size, angle, [opacity = 1])`

Since 1.0 · no permission

```lua
vh.on_frame(function() vh.draw_arrow(0.5, 0.2, 0.05, 90, 0.8) end)
```

### <a id="vhdraw_arrow3d"></a>`vh.draw_arrow3d`

a solid arrow lying in the world, `heading` in degrees. Options: `size`, `opacity`, `height`, `pitch` (degrees), `lead` (0 to 2 frames), `color` (`mint`, `blue`, `amber`, `pink`, `white`), `style` (`"chevron"`, `"arrow"` or `"goal"`, a ring with a pin above it), `turn` (true, or 0 to 1 for how much it glows), `hover`, `light`. At most 40 a frame

`vh.draw_arrow3d(x, y, z, heading, [{size, opacity, pitch, height, lead, color, turn, hover, light, style}])`

Since 1.0 · no permission

```lua
vh.on_frame(function()
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
  vh.draw_arrow3d(at.x, at.y + 3, at.z, 0, {size = 1, color = "mint"})
end)
```

### <a id="vhhold_lights"></a>`vh.hold_lights`

your lights for the next `ms` (1 to 1,000, 500 when left out); give them again before that time is over. The list takes the place of your last one, an empty list ends them. Each: `{x, y, z, r, g, b, range, intensity}`, colours 0 to 255 (255 when left out), `range` 0 to 60 m (7), `intensity` 0 to 100,000 (3). At most 16 for all mods together. `false`: none of these shine, your last ones go on until their time is over. `frames` and `missed`: in how many pictures the lights of all mods were drawn, and how many were left out

`vh.hold_lights(lights, [ms = 500])` -> `bool, frames, missed`

Since 1.1 · permission `natives`

- Each call replaces the lights of your last one: always give all of them. Each part of a bundle has lights of its own. A place that is missing is an error; a number outside of its bounds or more than 16 lights of all mods together only give false.

```lua
local fire = {{x = 100, y = 200, z = 11, r = 255, g = 140, b = 50, range = 7, intensity = 3}}
local timer = vh.every(300, function() vh.hold_lights(fire, 600) end)
vh.after(60000, function() vh.cancel(timer) vh.hold_lights({}) end)
```

### <a id="vhhold_camera"></a>`vh.hold_camera`

starts it, or goes on with it for the next `ms` (1 to 1,000, 500 when left out). Call it again before that time is over, every picture if you like: when you stop, the picture and the player go back by themselves. `vh.hold_camera(nil)` gives them back at once

`vh.hold_camera(camera or nil, [ms = 500])` -> `{x, y, z, pitch, yaw, lens, turned_pitch, turned_yaw, shown}; or nil, why`

Since 1.1 · permission `natives`

- It ends by itself when you do not ask again in time, and the player stands still while it runs. Angles are radians. Nil with a reason: another camera is on, or the game gives none. In testing: not seen in the game yet.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
vh.on_frame(function()
  if not looking then return end
  local c = vh.hold_camera({x = at.x, y = at.y, z = at.z + 0.7, reach = 15}, 500)
  if not c or vh.key_down("ESCAPE") then looking = false vh.hold_camera(nil) end
end)
```

### <a id="vhplay_camera"></a>`vh.play_camera`

starts a ride, also in the middle of another or over the camera you hold. `vh.play_camera(true, ms)` goes on with it for the next `ms` (1 to 1,000, 500 when left out): call it again before that time is over. `vh.play_camera(nil)` gives picture and player back

`vh.play_camera(ride or true or nil, [ms = 500])` -> `{at, total, x, y, z, pitch, yaw, lens, shown, done}; or nil, why`

Since 1.1 · permission `natives`

- Call it with true before the time is over, or it ends by itself. The menu moves the camera, so draw nothing that has to follow it. Nil with a reason: too far away, a mission, another camera. In testing: not seen in the game yet.

```lua
local at = vh.native("ENTITY::GET_ENTITY_COORDS", me, true)
rides = vh.play_camera({points = {{x = at.x - 6, y = at.y - 6, z = at.z + 1, yaw = -0.8, ms = 4000}, {x = at.x + 6, y = at.y - 6, z = at.z + 2, yaw = 0.8, lens = 35}}, bars = 2.39}) ~= nil
vh.on_frame(function()
  if not rides then return end
  local c = vh.play_camera(true, 500)
  if not c or c.done or vh.key_down("ESCAPE") then rides = false vh.play_camera(nil) end
end)
```

### <a id="vhcamera_path"></a>`vh.camera_path`

the way of a ride without riding it, for a line on the screen: `{total, times, places}`. `times`: when it is at which point, in ms; `places`: `{x, y, z, ms}` for the start and each of the steps (1 to 200, 60 when left out). Work it out once after a change, not in every picture

`vh.camera_path(ride, [steps = 60])` -> `{total, times, places}; or nil, why`

Since 1.1 · no permission

- Arithmetic only, but not little of it: once after a change, not in every picture. In testing.

```lua
local way = vh.camera_path({points = {{x = 0, y = 0, z = 5, ms = 3000}, {x = 10, y = 0, z = 5}, {x = 10, y = 10, z = 8}}}, 40)
for _, p in ipairs(way.places) do vh.log(p.ms .. " ms: " .. p.x .. ", " .. p.y) end
```
