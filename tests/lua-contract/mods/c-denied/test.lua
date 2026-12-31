T.noSweep = true
local needs = {
  natives = {"native", "throw", "hands_up", "go_limp", "anim_play", "say", "hush", "door_lock", "place_open", "horn", "hazard_lights", "wear_uniform", "wear_own", "face_picture", "hold_lights", "hold_camera", "play_camera"},
  look = {"weapon", "wears", "outfit", "road_near", "ray", "model_size", "water_at", "paint_colour", "speaking", "last_line"},
  spawn = {"spawn_vehicle", "spawn_ped", "spawn_object", "ask_object", "asked_object", "give_weapon", "add_part", "remove_part", "delete", "release"},
  cash = {"cash_add", "cash_take", "bank_add", "bank_take"},
  bag = {"give_item", "take_item"},
  files = {"read_file", "write_file"},
  menu = {"row", "widget_look"},
}
T.case("each names the line to add", function()
  for permission, list in pairs(needs) do
    for _, f in ipairs(list) do
      local ok, e = pcall(vh[f], nil)
      T.ok("vh." .. f, not ok and tostring(e):find("vh." .. f, 1, true) ~= nil and tostring(e):find("permissions = " .. permission, 1, true) ~= nil and tostring(e):find("manifest.ini", 1, true) ~= nil, tostring(e))
    end
  end
end)
T.case("the rest works without one", function()
  T.ok("store, timers, events, markers, clock", (pcall(vh.store.set, "a", 1)) and (pcall(vh.cancel, vh.after(10, print))) and vh.emit("c_denied") and vh.marker_add({x = 1, y = 2, z = 3}, "waypoint") ~= nil and vh.cash() ~= nil and vh.has("native"))
  T.ok("reading the menu's rows", (pcall(vh.row_state, "Tab", "Row")))
end)
