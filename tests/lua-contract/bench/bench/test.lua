T.noSweep = true
local out = {}
local function tell(what, ns) out[#out + 1] = string.format("%s %.0f", what, ns) T.log(what, string.format("%.0f ns", ns)) end
local function best(f)  -- the best of five rounds: the computer does other things as well
  local least = math.huge
  for _ = 1, 5 do
    local a = vh.clock() f() local d = vh.clock() - a
    if d < least then least = d end
    vh.wait(50)
  end
  return least * 1e6
end
local N = 20000
local empty = best(function() for _ = 1, N do end end)
local function cost(what, f) tell(what, (best(function() for _ = 1, N do f() end end) - empty) / N) end
local native, me = vh.native, vh.native("PLAYER::PLAYER_PED_ID")
local other = vh.native("PLAYER::PLAYER_PED_ID")
cost("lua: an empty function", function() end)
cost("vh.ticks", vh.ticks)
cost("native without arguments, an entity back", function() native("PLAYER::PLAYER_PED_ID") end)
cost("native with an entity, a bool back", function() native("ENTITY::DOES_ENTITY_EXIST", me) end)
cost("native with an entity, a vector back", function() native("ENTITY::GET_ENTITY_COORDS", me, true) end)
cost("native with a vector and numbers", function() native("ENTITY::SET_ENTITY_COORDS", me, {x = 1, y = 2, z = 3}, false, false, false, true, 0.0) end)
cost("entity == entity", function() return me == other end)
cost("tostring(entity)", function() return tostring(me) end)
cost("vh.has", function() return vh.has("store.keys") end)
vh.store.set("bench", {a = 1, b = {1, 2, 3}, c = "text"})
cost("store.get", function() return vh.store.get("bench") end)
cost("store.set, a number", function() vh.store.set("n", 5) end)
local value = {who = "entity 0000000000000001:0000000000000001", points = 12, list = {1.5, 2.5, 3.5}, on = true}
local text = vh.json.encode(value)
cost("json.encode, a usual event", function() return vh.json.encode(value) end)
cost("json.decode, the same", function() return vh.json.decode(text) end)
cost("page built again, 20 rows with help (per row)", (function()
  local n = 0
  return function()
    if n % 20 == 0 then Page:clear() end
    n = n + 1
    Page:toggle("Row", true, print) Page:help("What it does")
  end
end)())
Page:clear()
-- What the host does between the mod's own functions: from the first of 200 to the last.
local function row(what, start, stop)
  local least = math.huge
  local first, last
  local ids = start(200, function(i) if i == 1 then first = vh.clock() elseif i == 200 then last = vh.clock() end end)
  for _ = 1, 10 do
    first, last = nil, nil
    if what == "event" then vh.emit("bench", value) end
    vh.wait(50)
    if first and last and last - first < least then least = last - first end
  end
  stop(ids)
  return least * 1e6 / 199
end
tell("an event of the usual size for one listener", row("event", function(n, f)
  local ids = {} for i = 1, n do ids[i] = vh.on("bench", function() f(i) end) end return ids
end, function(ids) for _, id in ipairs(ids) do vh.off(id) end end))
tell("a timer that is due", row("timer", function(n, f)
  local ids = {} for i = 1, n do ids[i] = vh.every(50, function() f(i) end) end return ids
end, function(ids) for _, id in ipairs(ids) do vh.cancel(id) end end))
local on = true
tell("a frame function", row("frame", function(n, f)
  for i = 1, n do vh.on_frame(function() if on then f(i) end end) end return {}
end, function() on = false end))
T.pass("measured", table.concat(out, "; "))
