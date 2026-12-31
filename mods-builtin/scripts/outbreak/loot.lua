-- Searching: rooms behind the shop doors, and cars that stand about. It takes 3 to 8 seconds, you have to stay there, and it can be heard.
-- The rooms belong to the part Shops and counters: this mod asks it for the list ("rooms_ask") and to be let in ("inside_go"). Without that part
-- there are the cars.
return function(vh, H)
  local n, S, log = H.n, H.S, H.log
  local L = {}
  local ME = "outbreak"
  local TABLE = {}                                  -- use -> {least, most, {kind, weight}, sum}
  for line in (vh.read_file("loot.txt") or ""):gmatch("[^\r\n]+") do
    if line:sub(1, 1) ~= "#" then
      local use, least, most, rest = line:match("^(%w+) | (%d+) (%d+) | (.+)$")
      local t = {least = tonumber(least), most = tonumber(most), sum = 0}
      for kind, weight in (rest or ""):gmatch("(%a+) (%d+)") do
        if H.bag.NAMES[kind] then t[#t + 1] = {kind, tonumber(weight)} t.sum = t.sum + tonumber(weight) end
      end
      if use and #t > 0 then TABLE[use] = t else log("loot.txt: a line that does not fit: %s", line:sub(1, 60)) end
    end
  end
  L.TABLE = TABLE
  -- What lies in a place of this kind: {kind = count}. dice(a, b) answers a whole number like math.random. Pure.
  function L.roll(use, dice)
    local t, out = TABLE[use] or TABLE.car, {}
    for _ = 1, dice(t.least, t.most) do
      local k = dice(1, t.sum)
      for _, x in ipairs(t) do k = k - x[2] if k <= 0 then out[x[1]] = (out[x[1]] or 0) + 1 break end end
    end
    if (out.antidote or 0) > 1 then out.antidote = 1 end
    return out
  end

  local rooms, parts = {}, {}                       -- {id, x, y, z, kind, name}
  vh.on("rooms", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    if v.part == 1 then parts = {} end
    for _, r in ipairs(v.list) do if type(r) == "table" and tonumber(r.x) and tonumber(r.y) and tonumber(r.z) then parts[#parts + 1] = r end end
    if v.part == v.parts then rooms = parts parts = {} end
  end)
  function L.rooms() return rooms end
  function L.ask() if #rooms == 0 then vh.emit("rooms_ask", {}) end end

  -- ---------------------------------------------------------------- one prompt at a time, and one search
  local shown, shownKey
  local function offer(key, o)
    if key == shownKey then return end
    if shown then vh.note_close(shown) end
    shown, shownKey = nil, key
    if key then shown = vh.prompt(o) end
  end
  L.offer = offer
  local function empty(r) r.empty = r.empty or {} return r.empty end      -- id of a place -> the day it was emptied (the campaign keeps it)
  function L.isEmpty(id)
    local r = H.run
    local day = r and empty(r)[id]
    return day ~= nil and (r.day or 1) - day < 5
  end
  local function got(list)                          -- into the bag; the words for it
    local out = {}
    for _, k in ipairs({"food", "water", "medicine", "material", "ammo", "fuel", "antidote"}) do
      if list[k] and list[k] > 0 then
        local c = H.bag.give(k, list[k])
        out[#out + 1] = c > 0 and string.format("%s +%d", H.bag.NAMES[k], c) or H.bag.NAMES[k] .. ": your bag is full"
      end
    end
    return #out > 0 and table.concat(out, ", ") or "Nothing of use"
  end
  -- at: a place, or fn() -> place; ms; reach: how far it is heard; done(): when it is over. You have to stay within three metres.
  function L.search(o)
    local r = H.run
    if not r or r.search or r.ending then return false end
    o.from, o.said = r.ms, -1e9
    r.search = o
    offer(nil)
    return true
  end
  function L.give(list) vh.note{kind = "receipt", title = "Found", text = got(list), seconds = 5} H.count("searched") end
  local function searching(r, here)
    local o = r.search
    local at = type(o.at) == "function" and o.at() or o.at
    if type(at) ~= "table" or S.far(at, here) > 3.4 or math.abs(at.z - here.z) > 3 then r.search = nil vh.notify("Outbreak: you stopped searching") return end
    if r.ms - o.said >= 1000 then o.said = r.ms H.senses.make(here, o.reach, 3, "rummaging", true) end
    if r.ms - o.from >= o.ms then r.search = nil o.done() end
  end
  function L.part() local r = H.run local o = r and r.search return o and math.min(1, (r.ms - o.from) / o.ms) or nil end

  -- ---------------------------------------------------------------- cars
  local function carNear(r, here)
    r.cars = r.cars or {}
    local best, far
    for _, car in ipairs(vh.nearby_vehicles(8, 8) or {}) do
      if S.there(car) and not r.cars[tostring(car)] and not H.pedals(car) then
        local d = S.far(S.pos(car), here)
        if d < 4 and (not far or d < far) and n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, -1) == true and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) < 0.3 then best, far = car, d end
      end
    end
    return best
  end
  L.ALARM = 0.12                                    -- one car in eight cries out
  function L.car(car)
    local r = H.run
    if not r then return end
    r.cars[tostring(car)] = true
    L.search{at = function() return S.there(car) and S.pos(car) or nil end, ms = math.random(3000, 5000), reach = 22, name = "Searching the car", done = function()
      if math.random() < L.ALARM then
        n("VEHICLE::SET_VEHICLE_ALARM", car, true)
        r.alarm = {car = car, till = r.ms + 15000}
        H.senses.make(S.pos(car), 110, 15, "alarm")
        vh.note{kind = "alarm", title = "Outbreak", text = "The car's alarm! All of them hear it", seconds = 6}
      end
      L.give(L.roll("car", math.random))
    end}
  end
  local function hush(r) if r.alarm then if S.there(r.alarm.car) then n("VEHICLE::SET_VEHICLE_ALARM", r.alarm.car, false) end r.alarm = nil end end

  -- ---------------------------------------------------------------- rooms
  local function roomNear(here)
    local best, far
    for _, q in ipairs(rooms) do
      if math.abs(q.x - here.x) < 3 and math.abs(q.y - here.y) < 3 and math.abs(q.z + 1 - here.z) < 2.2 then
        local d = S.far(q, here)
        if d < 2.6 and (not far or d < far) then best, far = q, d end
      end
    end
    return best
  end
  function L.enter(q)
    local r = H.run
    if not r or r.hold or r.inside or r.ending then return end
    for _, m in ipairs(H.herd.list) do
      if m.up and m.sees and m.at and S.far(m.at, S.pos(S.me())) < 5 then return vh.notify("Outbreak: they are at your heels, not now") end
    end
    r.hold, r.search, r.from = true, nil, S.pos(S.me())
    r.going = {room = q, at = vh.ticks()}
    offer(nil)
    vh.emit("inside_go", {from = ME, room = q.id, text = "You slip inside ...", wait = 900})
  end
  local function spots(r)                           -- what there is to search in this room: up to four places
    local v = r.inside
    v.left = {}
    for _, name in ipairs({"counter", "back", "left", "right"}) do local p = v.spots[name] if p then v.left[#v.left + 1] = {name = name, x = p.x, y = p.y, z = p.z + 1} end end
  end
  local function share(list, k)                     -- a room's things on its places, one after the other. Pure.
    local out, i = {}, 0
    for j = 1, k do out[j] = {} end
    for _, kind in ipairs({"food", "water", "medicine", "material", "ammo", "fuel", "antidote"}) do
      for _ = 1, list[kind] or 0 do local t = out[i % k + 1] t[kind] = (t[kind] or 0) + 1 i = i + 1 end
    end
    return out
  end
  L.share = share
  L.BODY = 0.35                                     -- how often somebody lies in there
  vh.on("inside_ready", function(_, v)
    if type(v) ~= "table" or v["for"] ~= ME then return end
    local r = H.run
    local go = r and r.going
    if not go or go.room.id ~= v.id then if v.ok then vh.emit("inside_leave", {from = ME}) end return end
    r.going = nil
    if not v.ok then
      r.hold = nil
      return vh.notify(v.why == "floor" and "Outbreak: this door does not open" or "Outbreak: you cannot go in now")
    end
    r.inside = {id = v.id, use = v.use or "hall", name = v.name or go.room.name, spots = type(v.spots) == "table" and v.spots or {}, held = vh.ticks()}
    spots(r)
    local empty_ = L.isEmpty(v.id)
    r.inside.things = share(empty_ and {} or L.roll(r.inside.use, math.random), math.max(1, #r.inside.left))
    if empty_ then r.inside.left = {} end
    log("in %s (%s), %d places to search", tostring(v.id), tostring(v.use), #r.inside.left)
    vh.after(0, function()
      local room = r.inside
      for _, fn in ipairs(H.rooms) do if H.run == r and room and r.inside == room then fn(r, room) end end
    end)
    if not empty_ and r.inside.spots.back and H.cfg.special and math.random() < L.BODY then
      vh.after(0, function()                        -- still behind the dark picture
        local room = r.inside
        local m = room and H.herd.make("lying", room.spots.back, {inside = true})
        if not m then return end
        if H.run ~= r or r.inside ~= room then return H.herd.leave(m) end
        m.inside = true
        H.dead.lie(m)
      end)
    end
    vh.after(1200, function() if H.run == r then r.hold = nil end end)
  end)
  local function out(r)                             -- you stand in the street again: whoever was in there has lost the floor
    local v = r.inside
    if not v then return end
    r.inside, r.search = nil, nil
    if r.hold ~= "leaving" then r.hold = nil end
    offer(nil)
    for i = #H.herd.list, 1, -1 do local m = H.herd.list[i] if m.inside then H.herd.leave(m) end end
    if #v.left == 0 or v.took then empty(r)[v.id] = r.day or 1 if H.changed then H.changed() end end
  end
  vh.on("inside_left", function(_, v) if type(v) == "table" and v["for"] == ME and H.run then out(H.run) end end)
  function L.leave()
    local r = H.run
    if r and r.inside then offer(nil) r.search = nil vh.emit("inside_leave", {from = ME}) end
  end
  H.leaving[#H.leaving + 1] = function(r)           -- the mode ends in the usual way: out of the room first, behind the dark picture
    if not r.inside and not r.going then return end
    local held = r.hold                             -- the morning holds the mode already: it must not go on in between
    r.hold = "leaving"
    vh.emit("inside_leave", {from = ME})
    for _ = 1, 150 do if H.run ~= r or not r.inside and not r.going then break end vh.wait(100) end
    vh.dim(1, 0)
    r.hold = held
  end
  H.closing[#H.closing + 1] = function(r)           -- whatever ended it
    offer(nil)
    hush(r)
    if r.inside or r.going then vh.emit("inside_leave", {from = ME}) end
    r.inside, r.going, r.search = nil, nil, nil
  end

  -- ---------------------------------------------------------------- ten times a second
  local k = 0
  H.ticking[#H.ticking + 1] = function(r, me, here)
    k = k + 1
    if r.alarm and r.ms > r.alarm.till then hush(r) end
    if r.search then searching(r, here) return end
    if r.inside then
      local v = r.inside
      if vh.ticks() - v.held >= 4000 then v.held = vh.ticks() vh.emit("inside_hold", {from = ME}) end
      if k % 3 ~= 0 then return end
      local best, far
      for i, s in ipairs(v.left) do local d = S.far(s, here) if d < 1.7 and (not far or d < far) then best, far = i, d end end
      local door = v.spots.door
      if best then
        local s = v.left[best]
        offer("spot " .. s.name, {text = "Search here", at = s, radius = 1.8, on_use = function()
          L.search{at = s, ms = math.random(3000, 8000), reach = 16, name = "Searching", done = function()
            for i, x in ipairs(v.left) do if x == s then table.remove(v.left, i) break end end
            v.took = true                           -- whoever lies here hears it
            L.give(table.remove(v.things) or {})
          end}
        end})
      elseif door and S.far(door, here) < 1.8 then offer("out", {text = "Go outside", at = {x = door.x, y = door.y, z = door.z + 1}, radius = 2, on_use = L.leave})
      else offer(nil) end
      return
    end
    if k % 5 ~= 0 then return end
    if S.car(me) then return offer(nil) end
    local q = roomNear(here)
    if q then
      if L.isEmpty(q.id) then offer("room " .. q.id, {text = "Already searched", at = {x = q.x, y = q.y, z = q.z + 1}, radius = 2.6, on_use = function() vh.notify("Outbreak: there is nothing left in here for some days") end})
      else offer("room " .. q.id, {text = "Go in and search: " .. tostring(q.name):sub(1, 36), at = {x = q.x, y = q.y, z = q.z + 1}, radius = 2.6, on_use = function() L.enter(q) end}) end
      return
    end
    local car = carNear(r, here)
    if car then offer("car " .. tostring(car), {text = "Search the car", entity = car, radius = 4.5, on_use = function() L.car(car) end}) else offer(nil) end
  end
  function L.lost(r)                                -- twice a second while the picture is dark on the way in: an answer that never comes
    if r.going and vh.ticks() - r.going.at > 30000 then
      vh.emit("inside_leave", {from = ME})
      r.going, r.hold = nil, nil
      log("no answer from Shops and counters, 30 s")
      vh.notify("Outbreak: this door does not open")
    end
  end
  return L
end
