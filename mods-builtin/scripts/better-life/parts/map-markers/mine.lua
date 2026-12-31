-- Map markers: the markers you put on the map yourself, and the car you left. main.lua loads this file and hands over "app" (its page,
-- the arrow, where you are). Part of Better Life. VINCO (PolyForm Noncommercial 1.0.0).
--   spots     kept as {x, y, z, name, colour, no, note, star}: note: a text of yours, shown when you come there; star: a sign in the world; "no" is the number in the name Marker N, so a marker is called the same for ever
--   pins      a marker on the game's map for each of them. The game may refuse one: then the record is kept and there is no pin
--   car       {x, y, z} of the car you left, or false. "left" is the vehicle itself, as long as the game has it
-- Nothing in here asks the game anything in a frame: one look a second while you sit in a vehicle.
return function(vh, app)
  local MOST = 20                                -- nobody has tried yet how many the game's own map takes
  local LONGEST = 32                             -- bytes of a name
  local function n(name, ...) return vh.native(name, ...) end
  local function number(v) return type(v) == "number" and v == v and math.abs(v) < 1e6 end

  -- ---------------------------------------------------------------------------------------------- names
  local function whole(text) return utf8.len(text) ~= nil end
  local function shorten(text)                   -- between two letters, never inside one
    if #text > LONGEST then
      local cut = LONGEST
      while cut > LONGEST - 4 and (text:byte(cut + 1) or 0) & 0xC0 == 0x80 do cut = cut - 1 end
      text = text:sub(1, cut)
    end
    if whole(text) then return text end
    for off = 1, 3 do if whole(text:sub(1, -off - 1)) then return text:sub(1, -off - 1) end end     -- cut inside a letter by an older version
    return text
  end
  local function named(v) return type(v) == "string" and v:find("%S") and shorten(v) or nil end
  local function nameOf(s) return s.name or "Marker " .. s.no end
  local function taken(list, no)                 -- a marker with a name of yours keeps its number, too
    for _, s in ipairs(list) do if s.no == no or s.name == "Marker " .. no then return true end end
    return false
  end
  local function freeNumber(list)                -- the smallest one no other marker has
    local no = 1
    while taken(list, no) do no = no + 1 end
    return no
  end

  -- ---------------------------------------------------------------------------------------------- what is kept
  -- 0.10.0 wrote {x, y, z, name, colour}, older versions {x, y, z} alone; a marker without a name was called by its place in the list.
  local function read(kept)
    local list, nameless = {}, {}
    for i, v in ipairs(type(kept) == "table" and kept or {}) do
      if type(v) == "table" and number(v.x) and number(v.y) then
        local colour, no = math.tointeger(v.colour), math.tointeger(v.no)
        local s = {x = v.x, y = v.y, z = number(v.z) and v.z or 0, name = named(v.name), colour = app.colours[colour] and colour or 1,
                   note = type(v.note) == "string" and v.note:find("%S") and v.note:sub(1, 160) or nil, star = v.star == true or nil}
        list[#list + 1] = s
        if no and no >= 1 then s.no = no elseif not s.name then nameless[#nameless + 1] = {s, i} end
      end
    end
    for _, e in ipairs(nameless) do e[1].no = taken(list, e[2]) and freeNumber(list) or e[2] end
    return list
  end
  local spots = read(vh.store.get("spots", {}))
  local chosen = 1                               -- the one the rows of the page are about
  local pins = {}                                -- spot -> its marker on the game's map
  local function keep()
    local out = {}
    for i, s in ipairs(spots) do out[i] = {x = s.x, y = s.y, z = s.z, name = s.name, colour = s.colour, no = s.no, note = s.note, star = s.star} end
    vh.store.set("spots", out)
  end

  -- ---------------------------------------------------------------------------------------------- markers
  local function dress(id, name, colour)
    if colour and vh.has("marker_colour") then vh.marker_colour(id, colour) end
    if vh.has("marker_name") then vh.marker_name(id, name) end
  end
  local function pin(s)                          -- true: it is on the map
    local at = {x = s.x, y = s.y, z = s.z}
    local known, id = pcall(vh.marker_add, at, "own")      -- yours: the nearest of them wait at the edge of the menu's minimap
    if not known then id = vh.marker_add(at, "objective") end      -- an older menu does not know that word
    pins[s] = id
    if id then dress(id, nameOf(s), app.colours[s.colour]) end
    return id ~= nil
  end
  local function unpin(s)
    local id = pins[s]
    pins[s] = nil
    if id then vh.marker_remove(id) end
  end
  local function placeOf(s) for i, o in ipairs(spots) do if o == s then return i end end end
  local function add(at, name)
    if not at then return false end
    if #spots >= MOST then vh.notify("That is the limit: " .. MOST .. " markers") return false end
    local s = {x = at.x, y = at.y, z = at.z or 0, name = named(name), colour = 1}
    if not s.name then s.no = freeNumber(spots) end
    spots[#spots + 1] = s
    chosen = #spots
    keep()
    local shown = pin(s)
    app.rebuild()
    vh.notify("Marked: " .. nameOf(s) .. (shown and "" or ". It is kept, but the map takes no more markers"))
    return true
  end
  local function drop(s)                         -- exactly this one; false: it is gone already
    local i = placeOf(s)
    if not i then return false end
    table.remove(spots, i)
    unpin(s)
    app.drop(s)
    if chosen > i then chosen = chosen - 1 end   -- the chosen one stays chosen
    chosen = math.max(1, math.min(chosen, #spots))
    return true
  end
  local function removeOne()
    local s = spots[chosen]
    if s and drop(s) then keep() app.rebuild() end
  end
  local function removeAll()
    local all = table.move(spots, 1, #spots, 1, {})       -- those the question is about: one you add meanwhile stays
    local function go()
      for _, s in ipairs(all) do drop(s) end
      keep()
      app.rebuild()
    end
    if #all < 2 then return go() end
    vh.decide{title = "Remove all markers?", text = #all .. " markers go. This cannot be undone.",
              on_answer = function(id) if id == "yes" then go() end end}
  end
  local function rename()
    local s = spots[chosen]
    if not s then return end
    vh.ask_text("Name of this marker", nameOf(s), function(text)
      local name = named(text)
      if not name or not placeOf(s) then return end       -- the answer can come much later
      s.name = name
      keep()
      if pins[s] and vh.has("marker_name") then vh.marker_name(pins[s], name) end
      app.named(s, name)
      app.rebuild()
    end)
  end
  local function write()                         -- a note: opening it with nothing in it takes it away
    local s = spots[chosen]
    if not s then return end
    vh.ask_text("Your note about " .. nameOf(s), s.note or "", function(text)
      if not placeOf(s) or type(text) ~= "string" then return end
      s.note = text:find("%S") and text:sub(1, 160) or nil
      while s.note and not whole(s.note) do s.note = s.note:sub(1, -2) end
      keep()
      app.rebuild()
    end)
  end
  local function recolour(i)
    local s = spots[chosen]
    if not s or not app.colours[i] then return end
    s.colour = i
    keep()
    if pins[s] and vh.has("marker_colour") then vh.marker_colour(pins[s], app.colours[i]) end
  end
  local function here() return add(app.position()) end
  local function waypoint()
    if not n("HUD::IS_WAYPOINT_ACTIVE") then return vh.notify("Set a waypoint first, then press this again") end
    if app.position() then add(n("MAP::_GET_WAYPOINT_COORDS")) end
  end

  -- ---------------------------------------------------------------------------------------------- your car
  -- Yours is the vehicle you last sat in at the wheel. A taxi, a friend's car: never. The host's events do not say who drives, so
  -- that is looked at here. ride = the time from getting in to getting out: {car, wheel = you drove it}.
  local car = nil
  do
    local v = vh.store.get("car", false)
    car = type(v) == "table" and number(v.x) and number(v.y) and {x = v.x, y = v.y, z = number(v.z) and v.z or 0} or false
  end
  local left, carMark, ride = nil, nil, nil
  local function me() return n("PLAYER::PLAYER_PED_ID") or nil end
  local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function keepCar() vh.store.set("car", car and {x = car.x, y = car.y, z = car.z} or false) end
  local function showCar()
    if carMark then vh.marker_remove(carMark) end
    carMark = nil
    if not car or not app.cfg().car then return end
    carMark = there(left) and vh.marker_add_for(left, "friendly") or vh.marker_add({x = car.x, y = car.y, z = car.z}, "friendly")
    if carMark then dress(carMark, "My car") end
  end
  local function whereNow()                      -- the kept place follows the vehicle while it is there. Always the same table: the arrow knows it
    if not car or not there(left) then return car end
    local p = n("ENTITY::GET_ENTITY_COORDS", left, true)
    if p then car.x, car.y, car.z = p.x, p.y, p.z end
    return car
  end
  -- The other cars of yours, from Market apps ("my_cars"): a mark for each that is parked or waits for you, with the switch only. One that
  -- has a mark of its own there, or is the car you have just left, gets none here.
  local owned, ownMarks = {}, {}                 -- the list; id -> {m, x, y}
  local function showOwned()
    local on = {}
    if app.cfg().cars then
      for _, c in ipairs(owned) do
        local same = car and app.cfg().car and math.abs(car.x - c.x) < 6 and math.abs(car.y - c.y) < 6
        if not same then on[c.id] = c end
      end
    end
    for id, m in pairs(ownMarks) do
      local c = on[id]
      if not c or math.abs(c.x - m.x) > 2 or math.abs(c.y - m.y) > 2 then vh.marker_remove(m.m) ownMarks[id] = nil end
    end
    for id, c in pairs(on) do
      if not ownMarks[id] then
        local m = vh.marker_add({x = c.x, y = c.y, z = c.z}, "friendly")
        if m then dress(m, c.name) ownMarks[id] = {m = m, x = c.x, y = c.y} end
      end
    end
  end
  vh.on("my_cars", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    owned = {}
    for _, c in ipairs(v.list) do
      if type(c) == "table" and c.id ~= nil and (c.state == "parked" or c.state == "pickup") and not c.marked and number(c.x) and number(c.y) and #owned < 24 then
        owned[#owned + 1] = {id = tostring(c.id), name = named(c.name) or "My car", x = c.x, y = c.y, z = number(c.z) and c.z or 0}
      end
    end
    showOwned()
  end)
  local function forgetCar()
    if not car then return end
    app.drop(car)
    car, left = false, nil
    keepCar()
    showCar()
    showOwned()
  end
  local function parked(v)                       -- you got out of it
    if not there(v) then return end
    local p = n("ENTITY::GET_ENTITY_COORDS", v, true)
    if not p then return end
    if car then app.drop(car) end
    local place = {x = p.x, y = p.y, z = p.z}
    car, left = place, v
    keepCar()
    showCar()
    showOwned()
    vh.after(10000, function()                   -- it may have rolled on after you jumped out
      if car ~= place or not there(left) then return end
      local ped = me()
      if ped and n("PED::GET_VEHICLE_PED_IS_USING", ped, false) == left then return end
      whereNow()
      keepCar()
      if not app.cfg().car then return end
      if not carMark then showCar() end          -- the map had no room for it then
    end)
  end
  local function look()                          -- who drives? true when the game said in which vehicle you sit
    local ped = me()
    local v = ped and n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
    if not v then return false end
    if ride and ride.car ~= v then               -- from one into the other without setting a foot on the ground
      if ride.wheel then parked(ride.car) end
      ride = nil
    end
    ride = ride or {car = v, wheel = false}
    if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == ped then
      ride.wheel = true
      forgetCar()
    end
    return true
  end
  vh.every(1000, look)
  vh.on("entered_vehicle", function()
    if look() or not car then return end
    if left and n("PLAYER::GET_PLAYERS_LAST_VEHICLE") == left then forgetCar() end       -- the game does not say which one: it is the parked one
  end)
  vh.on("left_vehicle", function()
    local r = ride
    ride = nil
    if r then
      if r.wheel then parked(r.car) end
      return
    end
    local v = n("PLAYER::GET_PLAYERS_LAST_VEHICLE")                                       -- no look in this ride
    if v then parked(v) end
  end)

  vh.on("player_spawned", function()             -- a load may have taken the markers off the map: all of them once more
    vh.after(3000, function()
      for _, s in ipairs(spots) do unpin(s) pin(s) end
      showCar()
      for id, m in pairs(ownMarks) do vh.marker_remove(m.m) ownMarks[id] = nil end
      showOwned()
    end)
  end)

  -- ---------------------------------------------------------------------------------------------- for main.lua
  local function rows()
    local page = app.page
    page:section("Mark")
    page:action("Mark this spot", here)
    page:action("Mark my waypoint", waypoint)
    page:action("Lead me to my car", function()
      local p = whereNow()
      if p then app.lead(p, "My car") else vh.notify("No car left anywhere") end
    end)
    page:action("Stop leading me", app.stop)
    if #spots == 0 then return end
    chosen = math.max(1, math.min(chosen, #spots))
    page:section("My markers")
    local names = {}
    for i, s in ipairs(spots) do names[i] = nameOf(s) end
    page:choice("Marker", names, chosen, function(i) chosen = i app.rebuild() end)          -- the row Colour shows another one's colour now
    page:status("How far", function() return spots[chosen] and app.away(spots[chosen]) or "-" end)
    page:action("Lead me there", function() local s = spots[chosen] if s then app.lead(s, nameOf(s)) end end)
    page:action("Give it a name", rename)
    page:choice("Colour", app.colour_names, spots[chosen].colour, recolour)
    page:action("Write a note", write)
    page:status("Note", function() local s = spots[chosen] return s and s.note and s.note:sub(1, 60) or "none" end)
    page:help("You read it when you come there.")
    page:toggle("A favourite: its sign shows in the world", spots[chosen].star == true, function(on) local s = spots[chosen] if s then s.star = on or nil keep() end end)
    page:action("Remove this marker", removeOne)
    page:action("Remove all", removeAll)
  end
  return {
    add = add, here = here, rows = rows, spots = function() return spots end, name = nameOf, car = whereNow, car_setting = function() showCar() showOwned() if app.cfg().cars then vh.emit("my_cars_ask", {}) end end,
    start = function()
      for _, s in ipairs(spots) do pin(s) end    -- one the game refuses is not reported: it is kept all the same
      look()
    end,
  }
end
