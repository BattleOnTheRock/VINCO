# Lua API index

Every function a Lua mod can call, generated from the registrations in [`menu/luahost.cpp`](https://github.com/BattleOnTheRock/VINCO/blob/main/menu/luahost.cpp). The descriptions are in [[Lua mods|Lua-mods]] (from `docs/lua-api.md`). **Permission**: the `manifest.ini` line a mod needs for it when it has a `permissions` line (without one, everything is allowed).

| Function | Permission |
|---|---|
| `vh.add_part` | spawn |
| `vh.after` | – |
| `vh.aimed_entity` | – |
| `vh.ask_text` | – |
| `vh.back` | – |
| `vh.cancel` | – |
| `vh.cancel_all` | – |
| `vh.cash` | – |
| `vh.cash_add` | cash |
| `vh.cash_take` | cash |
| `vh.dim` | – |
| `vh.draw_arrow` | – |
| `vh.draw_arrow3d` | – |
| `vh.draw_rect` | – |
| `vh.draw_text` | – |
| `vh.emit` | – |
| `vh.every` | – |
| `vh.find_model` | – |
| `vh.game_time` | – |
| `vh.give_weapon` | spawn |
| `vh.gps_route` | – |
| `vh.guide` | – |
| `vh.has` | – |
| `vh.hotkey` | – |
| `vh.joaat` | – |
| `vh.key_down` | – |
| `vh.log` | – |
| `vh.marker_add` | – |
| `vh.marker_add_for` | – |
| `vh.marker_colour` | – |
| `vh.marker_move` | – |
| `vh.marker_name` | – |
| `vh.marker_remove` | – |
| `vh.marker_scale` | – |
| `vh.marker_sprite` | – |
| `vh.model_key` | – |
| `vh.model_name` | – |
| `vh.native` | natives |
| `vh.nearby_people` | – |
| `vh.nearby_vehicles` | – |
| `vh.notify` | – |
| `vh.off` | – |
| `vh.on` | – |
| `vh.on_frame` | – |
| `vh.page` | – |
| `vh.read_file` | files |
| `vh.remove_part` | spawn |
| `vh.row` | menu |
| `vh.row_state` | – |
| `vh.session` | – |
| `vh.spawn_object` | spawn |
| `vh.spawn_ped` | spawn |
| `vh.spawn_vehicle` | spawn |
| `vh.speedometer_cruise` | – |
| `vh.throw` | natives |
| `vh.ticks` | – |
| `vh.units` | – |
| `vh.vehicle_parts` | – |
| `vh.version` | – |
| `vh.wait` | – |
| `vh.world_to_screen` | – |
| `vh.write_file` | files |
| `page:action` | – |
| `page:choice` | – |
| `page:clear` | – |
| `page:info` | – |
| `page:link` | – |
| `page:open` | – |
| `page:section` | – |
| `page:slider` | – |
| `page:title` | – |
| `page:toggle` | – |
| `vh.json.decode` | – |
| `vh.json.encode` | – |
| `vh.store.clear` | – |
| `vh.store.delete` | – |
| `vh.store.get` | – |
| `vh.store.keys` | – |
| `vh.store.set` | – |
| `vh.hud.clear` | – |
| `vh.hud.hint` | – |
| `vh.hud.tip` | – |
| `vh.hud.toast` | – |

83 functions.

---
<sub>Generated from the repository by `tools/build_wiki.py`; edit the sources there, not this page.</sub>
