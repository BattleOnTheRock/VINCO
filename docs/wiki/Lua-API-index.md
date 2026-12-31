# Lua API index

Every function a Lua mod can call, from the table in [`menu/lua`](https://github.com/BattleOnTheRock/VINCO/blob/main/menu/lua/api.cpp). The descriptions are in [[Lua mods|Lua-mods]] (from `docs/lua-api.md`). **Permission**: the word that the `permissions` line of the mod's `manifest.ini` has to name (without such a line, everything is allowed).
They stand here in the order of that table: by subject, and there by group.

## The mod, time and events

| Function | Permission |
|---|---|
| `vh.allowed` | – |
| `vh.api` | – |
| `vh.has` | – |
| `vh.log` | – |
| `vh.notify` | – |
| `vh.translate` | – |
| `vh.version` | – |
| `vh.on_frame` | – |
| `vh.on_stop` | – |
| `vh.on_talk` | – |
| `vh.emit` | – |
| `vh.off` | – |
| `vh.on` | – |
| `vh.after` | – |
| `vh.cancel` | – |
| `vh.cancel_all` | – |
| `vh.clock` | – |
| `vh.every` | – |
| `vh.game_time` | – |
| `vh.paused` | – |
| `vh.ticks` | – |
| `vh.wait` | – |

## Natives, models, spawning

| Function | Permission |
|---|---|
| `vh.joaat` | – |
| `vh.native` | natives |
| `vh.find_model` | – |
| `vh.model_key` | – |
| `vh.model_name` | – |
| `vh.ask_object` | spawn |
| `vh.asked_object` | spawn |
| `vh.spawn_object` | spawn |
| `vh.spawn_ped` | spawn |
| `vh.spawn_vehicle` | spawn |
| `vh.add_part` | spawn |
| `vh.give_weapon` | spawn |
| `vh.remove_part` | spawn |
| `vh.hands_up` | natives |
| `vh.go_limp` | natives |
| `vh.anim_play` | natives |
| `vh.session` | – |
| `vh.vehicle_parts` | – |

## Pages of the menu, keys

| Function | Permission |
|---|---|
| `vh.page` | – |
| `page:action` | – |
| `page:toggle` | – |
| `page:choice` | – |
| `page:slider` | – |
| `page:section` | – |
| `page:info` | – |
| `page:status` | – |
| `page:link` | – |
| `page:help` | – |
| `page:no_profile` | – |
| `page:set` | – |
| `page:key` | – |
| `page:settings` | – |
| `page:clear` | – |
| `page:title` | – |
| `page:open` | – |
| `vh.back` | – |
| `vh.open_page` | – |
| `vh.open_wardrobe` | – |
| `vh.ask_text` | – |
| `vh.row` | menu |
| `vh.row_state` | – |
| `vh.widget_look` | menu |
| `vh.shown` | – |
| `vh.hotkey` | – |
| `vh.key_code` | – |
| `vh.key_down` | – |

## Settings and bundles

| Function | Permission |
|---|---|
| `vh.settings` | – |
| `vh.bundle` | – |

## Files, JSON, storage

| Function | Permission |
|---|---|
| `vh.read_file` | files |
| `vh.write_file` | files |
| `vh.json.encode` | – |
| `vh.json.decode` | – |
| `vh.store.get` | – |
| `vh.store.set` | – |
| `vh.store.delete` | – |
| `vh.store.keys` | – |
| `vh.store.clear` | – |
| `vh.save_state` | – |

## Notes, questions, the phone

| Function | Permission |
|---|---|
| `vh.note` | – |
| `vh.task_line` | – |
| `vh.prompt` | – |
| `vh.talk` | – |
| `vh.call` | – |
| `vh.decide` | – |
| `vh.note_close` | – |
| `vh.note_keys` | – |
| `vh.guide` | – |
| `vh.hud.hint` | – |
| `vh.hud.tip` | – |
| `vh.hud.toast` | – |
| `vh.hud.clear` | – |
| `vh.meter` | – |
| `vh.dim` | – |
| `vh.phone_app` | – |
| `vh.phone_remove` | – |
| `vh.phone_badge` | – |
| `vh.phone_open` | – |
| `vh.phone_call` | – |

## Screens

| Function | Permission |
|---|---|
| `vh.game_screens` | – |
| `vh.screen` | – |
| `vh.screen_open` | – |
| `vh.screen_close` | – |
| `vh.screen_refresh` | – |

## The world, people, money

| Function | Permission |
|---|---|
| `vh.delete` | spawn |
| `vh.release` | spawn |
| `vh.take_back` | spawn |
| `vh.adopt` | natives |
| `vh.throw` | natives |
| `vh.aimed_entity` | – |
| `vh.nearby_people` | – |
| `vh.nearby_vehicles` | – |
| `vh.ray` | look |
| `vh.model_size` | look |
| `vh.water_at` | look |
| `vh.road_near` | look |
| `vh.street` | – |
| `vh.gps_route` | – |
| `vh.doors_near` | – |
| `vh.door_lock` | natives |
| `vh.places_near` | – |
| `vh.place_open` | natives |
| `vh.hazard_lights` | natives |
| `vh.horn` | natives |
| `vh.car_mine` | – |
| `vh.car_picture` | – |
| `vh.face_picture` | natives |
| `vh.paint_colour` | look |
| `vh.weapon` | look |
| `vh.hit_bone` | – |
| `vh.wears` | look |
| `vh.outfit` | look |
| `vh.wear_uniform` | natives |
| `vh.wear_own` | natives |
| `vh.story_person` | – |
| `vh.say` | natives |
| `vh.speaking` | look |
| `vh.last_line` | look |
| `vh.hush` | natives |
| `vh.lines` | – |
| `vh.cash` | – |
| `vh.bank` | – |
| `vh.cash_add` | cash |
| `vh.cash_take` | cash |
| `vh.bank_add` | cash |
| `vh.bank_take` | cash |
| `vh.ledger` | cash |
| `vh.ledger_note` | cash |
| `vh.give_item` | bag |
| `vh.take_item` | bag |
| `vh.mission` | – |
| `vh.units` | – |
| `vh.scene` | – |
| `vh.speedometer_cruise` | – |

## Goods and weather

| Function | Permission |
|---|---|
| `vh.goods` | – |
| `vh.weather` | – |
| `vh.weather_name` | – |

## What you carry

| Function | Permission |
|---|---|
| `vh.carried` | – |

## Markers on the map

| Function | Permission |
|---|---|
| `vh.map_places` | – |
| `vh.marker_add` | – |
| `vh.marker_add_for` | – |
| `vh.marker_remove` | – |
| `vh.marker_colour` | – |
| `vh.marker_move` | – |
| `vh.marker_name` | – |
| `vh.marker_scale` | – |
| `vh.marker_sprite` | – |

## Drawing

| Function | Permission |
|---|---|
| `vh.world_to_screen` | – |
| `vh.draw_over` | – |
| `vh.draw_as` | – |
| `vh.draw_rect` | – |
| `vh.draw_text` | – |
| `vh.draw_icon` | – |
| `vh.draw_mark` | – |
| `vh.draw_arrow` | – |
| `vh.draw_arrow3d` | – |
| `vh.hold_lights` | natives |
| `vh.hold_camera` | natives |
| `vh.play_camera` | natives |
| `vh.camera_path` | – |

181 functions.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
