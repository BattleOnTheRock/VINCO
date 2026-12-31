# What is new in the Lua interface

[← Lua mods](lua-api.md)

`vh.api()` tells which version runs. The rules for these numbers: [Versions of the interface](lua-api.md#versions-of-the-interface). The newest is on top.

## 1.1 (in testing)

**New**

- `vh.phone_app` and the documents on the phone: `picture` on a row or a card, the kind `photo` for a large one, `face = true` on a card. Menu 1.0 ignores `picture` and `face`; the kind `photo` is an error there.
- The kind `input` on a page of the phone, and `vh.phone_call{...}`: writing and a call on the phone itself. `vh.ask_text` is written there too while it is open.
- While the phone is open, questions of mods wait until it is away. `urgent = true` in `vh.talk`, `vh.call` and `vh.decide` shows one at once. What a mod says while the player is in one of its apps stands on the phone.
- `vh.api()`, and `api = 1.1` in the manifest.
- `vh.settings{...}`: a page of settings drawn and kept by the menu, apart from the store.
- `vh.bundle{...}`: a mod in parts, each with a switch; `vh.part` in a part.
- `vh.allowed(group)`, and the groups `look`, `police`, `world` and `bag`.
- `page:no_profile()`.
- `facts` in `vh.decide{...}`: lines of a name and a value over the choice. Menu 1.0 ignores it.
- `vh.save_state()` and the event `save_loaded`: which save the stores belong to, and that a load has happened.
- `vh.screen{...}`, `vh.screen_open`, `vh.screen_close`, `vh.screen_refresh`: a shop, a machine or a counter as a card, a strip or a full page (`window`), with a page that is `empty`, a `time` that runs out, a `paper`, and screens that are a `question`; `vh.game_screens()` and the event `game_screen` tell which screens of the game are open.
- `vh.carried()`: what the player has on them, by the game's own count.
- The look `bag` of `vh.screen{...}` with `act` and `hidden`: a window with places, things that are moved between them, keys and papers.
- `vh.hold_lights(list, ms)`: lights in the world that the hook draws in every frame, so that they do not flicker.
- `vh.hold_camera(camera, ms)`: a free camera for your mod that the player flies, near a place you name. It goes back by itself.
- `vh.play_camera(ride, ms)`: the same camera along two to twenty points, worked out by the menu, with lens, pace of the world, black bars and a screen without displays; `vh.camera_path(ride, steps)` shows the way beforehand.
- `vh.ask_object(model, vector)` and `vh.asked_object(ticket)`: a thing whose model loads while the game and your mod go on.
- `vh.ray(from, to, options)` and `vh.model_size(key)`: what is in the way, and how large a thing is.
- `vh.water_at(vector)`: is there water at a place, and how high does it lie.
- `vh.map_places(key, list)`: places of your mod on the map of the pause menu, with symbol, name and legend ([map-places.md](map-places.md)).
- `vh.native`: nine functions for things of the map take the whole key of a model, as `vh.find_model` gives it: `GET_CLOSEST_OBJECT_OF_TYPE` (its first argument is a place, not an entity), `DOES_OBJECT_OF_TYPE_EXIST_AT_COORDS`, `PIN_CLOSEST_MAP_ENTITY`, `IS_ENTITY_TOUCHING_MODEL`, `CREATE_MODEL_HIDE`, `CREATE_MODEL_HIDE_EXCLUDING_SCRIPT_OBJECTS`, `REMOVE_MODEL_HIDE`, `CREATE_MODEL_SWAP` and `REMOVE_MODEL_SWAP`.
- `vh.hazard_lights(entity, on)`: both indicators together, by the car's own hazard light where it has one.
- `vh.go_limp(ped, ms, most, kind)` and `vh.anim_play(ped, dictionary, clip, ms, flags)`: a body that gives way, and single clips of the game.
- `vh.horn(entity, how)`: the horn of a vehicle, `short`, `twice` or `long`; it ends by itself.
- `vh.face_picture(who, [what])`, and `face = "lucia"` or `"jason"` on a card of the phone: a picture of the player's face, a placeholder.
- `vh.car_mine(entity, id)` and `vh.car_picture(id)`: a picture of the player's very car on the pages of a mod.
- `vh.paint_colour(part)`: the colour behind the number of a paint, for the cars of the traffic as well.
- `vh.weather()`: the weather one sees and the one that is coming, without any permission.
- `vh.open_wardrobe()`: the wardrobe of the menu, for a room of your own or a changing room.
- `vh.wear_uniform(job)` and `vh.wear_own()`: a uniform on the player for as long as a job lasts.
- `vh.ledger{...}`, `vh.ledger_note` and the event `ledger_new`: the account book of all mods. `vh.cash_add`, `vh.cash_take`, `vh.bank_add` and `vh.bank_take` take what it is for as a second argument.
- Lines of the manifest: `requires`, `conflicts`, `load_after`, `api`, `permission_reasons`.

**Different for mods from outside**

- A mod without a `permissions` line gets none of the groups until the player has answered once. Until now it could do everything. Add the line, and your mod starts without that question.
- The player can refuse a group. The function is then an error you can catch; ask `vh.allowed` first.
- `vh.weapon`, `vh.wears`, `vh.outfit`, `vh.road_near`, `vh.speaking` and `vh.last_line` belong to `look`, `vh.give_item` and `vh.take_item` to `bag`. Whoever names `natives` or `cash` still has them.
- Two folders with the same `id` no longer run together.

**Going:** nothing.

## 1.0

The interface of VINCØ 1.0.0. It has no `vh.api`. Its functions are those marked *Since 1.0* in the [reference](lua-reference.md).
