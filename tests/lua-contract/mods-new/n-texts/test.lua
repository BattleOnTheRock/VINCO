T.noSweep = true
local function names(what, parts, f, ...)
  local ok, e = pcall(f, ...)
  local good = not ok
  for _, p in ipairs(parts) do good = good and tostring(e):find(p, 1, true) ~= nil end
  T.ok(what, good, ok and "no error" or e)
end
T.case("an error names the function and the value", function()
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  names("a native, its argument and what was given", {"ENTITY::GET_ENTITY_COORDS", "argument 1", "entity", "number"}, vh.native, "ENTITY::GET_ENTITY_COORDS", 5, true)
  names("too few", {"ENTITY::GET_ENTITY_COORDS", "2", "1"}, vh.native, "ENTITY::GET_ENTITY_COORDS", me)
  names("a vector's field", {"ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "argument 2", "z"}, vh.native, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me, {x = 1, y = 2})
  names("after", {"vh.after", "argument 1"}, vh.after, "x", print)
  names("cash_add", {"vh.cash_add", "1", "5000"}, vh.cash_add, 9000)
  names("spawn_ped", {"vh.spawn_ped", "argument 2", "y"}, vh.spawn_ped, 5, {x = 1, z = 2})
  names("draw_text", {"vh.draw_text", "argument 5"}, vh.draw_text, "x", 0, 0, 0.02, "red")
  names("a misspelt native: the nearest names", {"GET_ENTITY_COORDS"}, vh.native, "ENTITY::GET_ENTITY_CORDS", me, true)
  names("the group is missing", {"ENTITY::GET_ENTITY_COORDS"}, vh.native, "GET_ENTITY_COORDS", me, true)
end)
T.case("texts are cut between characters", function()
  local long = "x" .. ("ä"):rep(400)
  local function clean(what, s, most) T.ok(what, #s <= most and #s >= most - 3 and utf8.len(s) ~= nil, #s .. " bytes, " .. tostring(utf8.len(s))) end
  vh.talk({text = "x", options = {long}}) clean("an answer given as a text", T.panel().options[1].text, 70) T.answer("1")
  T.mark() vh.note(long) clean("a note given as a text", T.notices(), 300)
end)
T.case("a job line that went by itself frees its name", function()
  for i = 1, 24 do vh.task_line("n" .. i, {left = "x"}) end
  vh.wait(1300)
  T.ok("the 25th name later", (pcall(vh.task_line, "later", {left = "x"})))
end)
T.case("nobody, half a character, a setting without a default", function()
  local id = vh.marker_add_for(nil)
  T.ok("a marker for nobody is no marker (today it stands at 0, 0, 0)", id == nil, tostring(id))
  if id then vh.marker_remove(id) end
  T.ok("half a pair is no text for JSON", vh.json.decode('"\\ude00"') == nil and vh.json.decode('"\\ud83d"') == nil and vh.json.decode('"\\ud83d\\ude00"') == "\u{1F600}")
  names("a setting without a default", {"settings", "speed", "default"}, function()
    vh.page("x"):settings({{id = "speed", label = "Speed", min = 1, max = 5}})
  end)
end)
