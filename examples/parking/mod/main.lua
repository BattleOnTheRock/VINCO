-- Parking: keeps up to five cars by name, with their parts, and brings them back.
-- Example of VINCO (PolyForm Noncommercial 1.0.0). What to look at for what: README.md. Every vh function: docs/lua-api.md.
local MOST, FAR, SHOWN, MANY = 5, 100, 30000, 16               -- cars; metres (vh.nearby_vehicles sees 120); ms the marker stays; see sight
local cars = vh.store.get("cars", {})                          -- {{name, model, parts, x, y, z, h}, ...}: the stored list itself, not a copy
local out = {}                                                 -- name -> {car, mark}: the ones this mod has brought and not yet taken away
local first = {}                                               -- name -> the car that was kept: not ours, but it may still stand in its place
local busy = false
local page, list = vh.page("Parking"), vh.page("Take one off the list")

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end      -- nil while the game loads
local function carOf(ped) return ped and n("PED::GET_VEHICLE_PED_IS_USING", ped, false) end
local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) end

local function unmark(o)
  if o.mark then vh.marker_remove(o.mark) o.mark = nil end
end
-- Takes a car of this mod away. One you sit in is only let go: the menu deletes it later, when nobody looks.
local function away(name)
  local o = out[name]
  if not o then return end
  out[name] = nil
  unmark(o)
  if not there(o.car) then return end                         -- the game took it already
  if carOf(me()) == o.car then vh.release(o.car) else vh.delete(o.car) end
end

local function metres(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
-- How far from you does the list of cars nearby tell the whole truth? The game itself names only the nearest cars, and we do not know how many.
-- The menu adds cars that people around you know of, so the last car of a long list can be far away with others missing before it.
-- We trust the first 16: up to the last of these it is dense, and what is further away counts as unknown. A shorter list is all there is.
local function sight(you)
  local near = vh.nearby_vehicles(120, 32)
  if #near < MANY then return math.huge end
  for i = MANY, 1, -1 do
    local p = there(near[i]) and n("ENTITY::GET_ENTITY_COORDS", near[i], true)
    if p then return metres(p, you) end
  end
  return 0
end
-- Does a vehicle stand within so many metres of a place? Two cars in one place throw each other about. The car called `but` does not count.
local function taken(at, room, but)
  local all = vh.nearby_vehicles(120, 32)                      -- up to a quarter of a second old, and it may leave out the car you sit in
  for _, o in pairs(out) do all[#all + 1] = o.car end
  for _, car in pairs(first) do all[#all + 1] = car end
  all[#all + 1] = carOf(me())
  for _, car in ipairs(all) do
    local p = car ~= but and there(car) and n("ENTITY::GET_ENTITY_COORDS", car, true)
    if p and metres(p, at) < room then return true end
  end
  return false
end
-- Where a car can go: to where it stood, else to the first free side of you. nil when all is full.
local BESIDE = {{x = 6, y = 1, z = 0.5}, {x = -6, y = 1, z = 0.5}, {x = 0, y = 9, z = 0.5}, {x = 0, y = -9, z = 0.5}}  -- right, left, in front, behind
local function placeFor(c, ped, old)                           -- old: the one this mod brought before, it goes first
  local at, home = n("ENTITY::GET_ENTITY_COORDS", ped, true), {x = c.x, y = c.y, z = c.z + 0.5}
  local known = metres(home, at) + 3 <= sight(at)              -- else a car may stand there that is not in the list
  if math.sqrt((at.x - c.x) ^ 2 + (at.y - c.y) ^ 2) <= FAR and known and not taken(home, 3, old) then return home, c.h end  -- radians, as the game gives them
  for _, side in ipairs(BESIDE) do
    local place = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", ped, side)
    if not taken(place, 5, old) then return place, n("ENTITY::GET_ENTITY_HEADING", ped) end
  end
end

local build                                                    -- below; the two functions before it need the name already
local function keep()
  local ped = me()
  local car = carOf(ped)
  if not car then return vh.notify("Sit in the car you want to keep") end
  if #cars >= MOST then return vh.notify("The parking is full: " .. MOST .. " cars. Take one off the list first") end
  -- Everything is read now: while you type, the car may drive on, blow up or vanish.
  local at, model = n("ENTITY::GET_ENTITY_COORDS", car, true), vh.model_key(car)
  if not at or not model then return vh.notify("This one cannot be kept: the game does not say what it is") end
  local parts, complete = vh.vehicle_parts(car)
  local new = {model = model, parts = complete and parts or nil, x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", car)}
  vh.ask_text("Name of this car", vh.model_name(model) or "My car", function(text)     -- not called when the player leaves with Esc
    new.name = text:match("^%s*(.-)%s*$")
    if new.name == "" then return vh.notify("A car needs a name") end
    for _, c in ipairs(cars) do if c.name == new.name then return vh.notify("There is one called " .. c.name .. " already") end end
    if #cars >= MOST then return end
    cars[#cars + 1] = new
    vh.store.set("cars", cars)
    first[new.name] = car
    vh.notify("Kept: " .. new.name .. (new.parts and "" or " (without its parts: the game did not tell all of them)"))
    vh.emit("parking_kept", {name = new.name})                 -- other mods can listen: vh.on("parking_kept", function(_, v) ... end)
    build()
  end)
end

-- The parts it had and no others. First off, then on: parts can exclude each other.
local function fit(car, wanted)
  local want, has = {}, {}
  for _, id in ipairs(wanted) do want[id] = true end
  for _, id in ipairs((vh.vehicle_parts(car))) do
    has[id] = true
    if not want[id] then vh.remove_part(car, id) end
  end
  for _, id in ipairs(wanted) do if not has[id] then vh.add_part(car, id) end end
end

local function bring(c)
  if busy then return end
  if vh.mission() then return vh.notify("Not during a mission") end
  local old, mine = out[c.name] and out[c.name].car, carOf(me())
  if mine and (mine == old or mine == first[c.name]) then return vh.notify("You are sitting in it") end
  busy = true
  vh.after(0, function()                                       -- vh.wait only works in the function of a timer
    local ped = me()
    if not ped then busy = false return end                    -- the game loads
    local place, heading = placeFor(c, ped, old)
    if not place then
      busy = false
      return vh.notify("No room for it here: go where there are fewer cars")
    end
    away(c.name)                                               -- the old one first: never two of the same
    local car = vh.spawn_vehicle(c.model, place, heading)
    if car then
      local o = {car = car, mark = vh.marker_add_for(car, "friendly")}            -- mark may be nil: then there is just none
      out[c.name] = o
      vh.after(SHOWN, function() unmark(o) end)
      vh.wait(300)                                             -- the car settles, the game goes on; anything may have happened after it
      if out[c.name] ~= o then                                 -- taken off the list meanwhile: that has said so already
      elseif not there(car) then
        away(c.name)
        vh.notify(c.name .. " is gone again")
      else
        if c.parts then fit(car, c.parts) end
        vh.notify(c.name .. " is here")
      end
    else
      vh.notify("No car this time. Is SETTINGS > Labs > experimental spawning on?")
    end
    busy = false
  end)
end

function build()                                               -- both pages anew from the list; a page is made once and filled again
  page:clear()
  page:action("Keep this car", keep)
  page:help("Remembers the car you sit in: model, parts and place. The car itself stays where it is.")
  if #cars > 0 then page:section("Bring one") end
  for _, c in ipairs(cars) do
    page:action(c.name, function() bring(c) end)
    page:help((vh.model_name(c.model) or "A model without a name") .. (c.parts and ", " .. #c.parts .. " parts" or ""))
  end
  if #cars > 0 then page:link("Take one off the list", list) end
  list:clear()
  for i, c in ipairs(cars) do
    list:action("Forget " .. c.name, function()
      away(c.name)
      first[c.name] = nil                                      -- it stays where it is, it was never ours
      table.remove(cars, i)
      vh.store.set("cars", cars)
      vh.notify("Forgotten: " .. c.name)
      build()                                                  -- allowed here, although this row goes with it
    end)
  end
  if #cars == 0 then list:info("Nothing is kept.") end
end
build()

-- After a death or a load the game has cleaned up: forget the cars that are gone.
vh.on("player_spawned", function()
  for name, o in pairs(out) do
    if not there(o.car) then unmark(o) out[name] = nil end     -- taking an entry out while walking through is allowed in Lua
  end
end)
vh.on_stop(function() for name in pairs(out) do away(name) end end)
