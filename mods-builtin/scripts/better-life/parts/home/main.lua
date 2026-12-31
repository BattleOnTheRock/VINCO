-- Home and sleep: your homes, and a night's rest in them or anywhere else. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing.
--   homes     homes.txt lists what is for sale all over Leonida, and up to five spots are your own: a home marker, "Go home", rent
--   agency    estate.lua: the app Homes on the phone, viewings, mortgages, offers, signs and keys in the world
--   land      grounds.txt and grounds.lua: airfields, helipads, docks, shops and plots, sold by the same agency. They are yours, but
--             nobody lives there: mine() has the homes, all() has both
--   inside    a good bed, a kitchen (a meal a day for the Needs mod), a medicine cabinet (Gauze and Painkillers, the game's own
--             items), an alarm, a safe for cash; burglars may open a safe without an alarm while you are away
--   people    people.lua: tenants, neighbours, burglars you can walk in on, guests, and furniture you can see (off)
--   low       low.lua: wanted, and behind your own door: the stars go one by one, unless somebody saw you go in
--   doorstep  doorstep.lua: neighbours who ask for something, the builders at the door, how a day begins and ends at home
--   mate      resident.lua: whichever of Jason and Lucia you do not play lives with you; notes and messages, or in person (off)
--   motels    motels.lua: rooms of the game for 24 hours, paid at the door
--   sleep     the screen goes dark, the clock moves on, you wake up rested. Where you lie down matters: your good bed, your home,
--             a roof, a parked car, the street, the rain. In the street somebody may wake you or go through your pockets.
--   wait      wait.lua: a key, and the clock runs on fast to the hour you chose while you stand or sit there. No rest comes of it
-- Buildings stay as the game has them. Where a home has real doors with a lock, estate.lua unlocks them for you; many homes have none. Homes, furniture and safe are kept by this
-- mod, not by the game's save. The price is taken from your wallet through the game's own pay-out. The game's own screen fade needs
-- arguments nobody has documented, so the menu darkens the screen (vh.dim).
-- Events: "homes" {value, count, kinds} for Economy (property tax) and Planner, "slept" {hours, good, place} for Needs and Injuries, "fed" {food, drink} for
-- Needs. Deeds in the phone's Documents (events "docs_ask", "docs", "doc_do").
-- The Pegassi Residences penthouse is no longer for sale (2026-12-19): hostile guards; whoever bought it gets the price back.

local withRooms                                   -- homes with rooms to walk into, in testing (rooms.lua)
local LIST = {}                                   -- everything the agency sells: homes.txt, then grounds.txt (h.land)
do
  local taken = {}
  local kinds = {homes = {room = true, trailer = true, house = true, flat = true, villa = true}, grounds = {airstrip = true, helipad = true, hangar = true, dock = true, boathouse = true, shop = true, plot = true}}
  for _, file in ipairs({"homes", "grounds"}) do for line in ((vh.has("read_file") and vh.read_file(file .. ".txt")) or ""):gmatch("[^\r\n]+") do
    local f = {}
    for v in (line .. "|"):gmatch("([^|]*)|") do f[#f + 1] = v end
    local x, y, z, size, rooms, price = tonumber(f[4]), tonumber(f[5]), tonumber(f[6]), math.tointeger(tonumber(f[7])), math.tointeger(tonumber(f[8])), math.tointeger(tonumber(f[9]))
    if line:sub(1, 1) ~= "#" and kinds[file][f[2]] and f[1] ~= "" and not taken[f[1]] and #LIST < 200 and x and y and z and size and rooms and price and price > 0 then
      taken[f[1]] = true
      LIST[#LIST + 1] = {id = f[1], kind = f[2], name = f[3] ~= "" and f[3] or f[1], x = x, y = y, z = z, size = size, rooms = rooms, price = price, area = f[10] or "Leonida",
        worn = f[11] == "worn" or nil, proven = f[11] == "proven" or nil}      -- proven: somebody stood there in the game, so you arrive without having been at the door
      if file == "grounds" then                    -- rooms: how many things stand there; fits: how large; r: metres round it
        local h = LIST[#LIST]
        h.land, h.fits, h.r, h.worn, h.proven = true, f[11] ~= "-" and f[11] or nil, tonumber(f[12]) or 30, f[13] == "worn" or nil, nil
      end
    end
  end end
  local text = vh.has("read_file") and vh.read_file("rooms.lua")
  if text then withRooms = load(text, "=rooms")()(vh, LIST, taken) end
end
local RETIRED = {pegassi = {name = "Pegassi Residences penthouse", price = 19500}}
local SPOT_PRICE, MAX_SPOTS = 5000, 5
local QUICK = 25000                               -- worth more than this, a home is sold through the agency only
local NEAR, NEAR_UP = 30, 15  -- metres on the map, and at most this much higher or lower: inside a home of yours
local DOOR = 7                -- in the open: at the house itself, not down the street (the player, 2026-12-30)
local owned = vh.store.get("owned", {})
if withRooms then withRooms.mine(owned) end       -- what is yours is in the list before anybody looks for it
local spots = vh.store.get("spots", {})  -- your own spots: {name, x, y, z}
local owed = vh.store.get("owed", 0)     -- money still to give back for a retired home
local marks, placed = {}, {}           -- the markers on the map; placed: the same by colour and place
local cfg = {sale = true, rent = 0}   -- the Homes page's settings
local estate                          -- the agency (estate.lua)
local people                          -- who lives there (people.lua); nil without stage.lua
local busy, nextTick = false, 0
-- what a home can get: id, name, price, what it does
local EXTRAS = {
  {"bed", "Good bed", 800, "Resting here counts a quarter more."},
  {"kitchen", "Kitchen", 1200, "One meal and a drink a day, for the Needs mod."},
  {"cabinet", "Medicine cabinet", 900, "Two Gauze and one pack of Painkillers a day."},
  {"alarm", "Alarm", 1500, "Burglars stay away."},
  {"safe", "Safe", 1000, "Keeps cash for you: robbers and hospital bills can't reach it."},
  {"gym", "Training corner", 900, "Training at home brings as much as a gym, for the Needs mod."},
  {"dog", "Place for a dog", 250, "A basket and a bowl, for the Pet dog mod."},
}
local GAUZE, PAINKILLERS = 0xA059B91C, 0x3ADCAB33
local SAFE_MAX = 100000
local extras = vh.store.get("extras", {})        -- home key -> {bed = true, ...}
local safe = vh.store.get("safe", 0)             -- one sum, reached from every home with a safe
local used = vh.store.get("used", {})            -- "home key.what" -> day of the month it was used

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local paid = vh.store.get("paid", {})            -- home key -> what it cost
local doors = vh.store.get("doors", {})          -- home key -> where you arrive: the spot you took the keys at
local empty = vh.store.get("empty", {})          -- home key -> true: not let while you are away
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function distText(d) -- metres in the menu's units
  if imperial() then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function far(d) return distText(d) end
local function keyOf(h) return h.id or string.format("spot_%d_%d", math.floor(h.x), math.floor(h.y)) end
local function has(h, what) local e = extras[keyOf(h)]; return type(e) == "table" and e[what] == true end
local function worth(h)                          -- its price and half of what went into it
  local sum = tonumber(paid[keyOf(h)]) or h.price or SPOT_PRICE
  for _, e in ipairs(EXTRAS) do if has(h, e[1]) then sum = sum + e[3] // 2 end end
  return sum
end
local function letWorth(h)                       -- what the rent is counted from: the home, not the bargain you made
  return math.max(worth(h), h.price or 0)
end
local function arrival(h)                         -- nil: a home bought on the phone whose keys still wait at the door
  local d = doors[keyOf(h)]
  if type(d) == "table" and tonumber(d.x) and tonumber(d.y) and tonumber(d.z) then return d end
  return (h.proven or not h.id) and h or nil
end
local bought = vh.store.get("bought", {})        -- home key -> the date it was bought
local function deed(h)                            -- the date in it, and a letter that leads to it
  local year = n("CLOCK::GET_CLOCK_YEAR") or 0     -- the game counts from 1970: written down it is 56 more, as on the papers
  bought[keyOf(h)] = string.format("%04d-%02d-%02d", year > 0 and year < 2000 and year + 56 or year, (n("CLOCK::GET_CLOCK_MONTH") or 0) + 1, n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 0)   -- months count from 0
  vh.store.set("bought", bought)
  vh.emit("mail", {from = "home", sender = "Land registry", subject = "your deed", text = "The home is yours. The deed is in your Documents.", app = "phone.docs", path = "d:home|" .. keyOf(h)})
end
-- The clock moves on by whole minutes. ADD_TO_CLOCK_TIME also turns the day over (rent, bills and needs count days); should it
-- not do what its name says, the time is set the old way.
local function passTime(minutes)
  local before = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
  local want = (before + minutes) % 1440
  n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0)
  local off = (n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES") - want) % 1440
  local slack = math.min(3, minutes // 2)          -- a step of a minute or two (wait.lua) may not hide in it
  if off > slack and off < 1440 - slack then
    if minutes > 10 then vh.log("clock: ADD_TO_CLOCK_TIME was off by " .. off .. " minutes, set directly") end
    n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false)
  end
end
local function wanted(me) return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 end

-- A retired home that was bought: its price is owed back once.
for id, r in pairs(RETIRED) do
  if owned[id] then
    owned[id] = nil
    owed = owed + r.price
    vh.store.set("owned", owned)
    vh.store.set("owed", owed)
    vh.notify("Homes: the " .. r.name .. " is no longer for sale (guards) - get your $" .. r.price ..
      " back on the Homes page")
  end
end

do                                                -- a home that is not in homes.txt stays yours in the store, and is back when the list has it again
  local known, gone = {}, {}
  for _, h in ipairs(LIST) do known[h.id] = true end
  for id in pairs(owned) do if not known[id] then gone[#gone + 1] = tostring(id) end end
  if #gone > 0 then vh.log("home: yours, but not in homes.txt: " .. table.concat(gone, ", ")) end
end

-- Every home you own (bought ones and your own spots), with a name and coordinates.
local function mine()
  local list = {}
  for _, h in ipairs(LIST) do
    if owned[h.id] and not h.land then list[#list + 1] = h end
  end
  for _, s in ipairs(spots) do list[#list + 1] = s end
  return list
end
local function all()                              -- and the land, the docks and the shops of grounds.txt behind them
  local list = mine()
  for _, h in ipairs(LIST) do if h.land and owned[h.id] then list[#list + 1] = h end end
  return list
end

-- Where nobody falls through a floor that is not loaded yet: held until the ground is there (at most 8 s).
local held                                        -- who: somebody else may be played by the time they are let go
local function hold(ped, on) held = on and ped or nil; if ped then n("ENTITY::FREEZE_ENTITY_POSITION", ped, on) end end
vh.on_stop(function() if held then hold(held, false) end if busy then vh.dim(0, 300) end end)      -- off in the middle of a sleep, a shower or a taxi home: light again
local function putAt(p)
  local ped = myPed()
  if not ped then return end
  n("STREAMING::REQUEST_COLLISION_AT_COORD", p)
  n("ENTITY::SET_ENTITY_COORDS", ped, p, false, false, false, false, -1.0)
  hold(ped, true)
  for _ = 1, 40 do
    vh.wait(200)
    if n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then break end
  end
  hold(ped, false)
end
local function phoneUp()                          -- a move with the phone in the hand leaves it stuck (seen in the game)
  local ok, state = pcall(n, "_UNNAMED::_0xA0567FFC02A30D36", myPed())
  return ok and math.type(state) == "integer" and state >= 0
end

local function placeMarks(fresh)                  -- only what differs is made or taken away; fresh: all of them once more
  local want, new = {}, {}
  local function add(at, green) want[string.format("%s %.1f %.1f %.1f", green and "sale" or "mine", at.x, at.y, at.z)] = {at = at, green = green} end
  for _, h in ipairs(all()) do add(arrival(h) or h) end
  local me = myPed()
  for _, h in ipairs(cfg.sale and estate and estate.onMap(me and posOf(me)) or {}) do add(h, true) end
  for key, m in pairs(placed) do
    if want[key] and not fresh then new[key] = m else vh.marker_remove(m) end
  end
  for key, w in pairs(want) do
    if not new[key] then
      local m = vh.marker_add({x = w.at.x, y = w.at.y, z = w.at.z}, w.green and "objective" or "safehouse")
      if m and w.green then vh.marker_colour(m, "green") end
      new[key] = m                                -- nil: the game refused it, the next round tries again
    end
  end
  placed, marks = new, {}
  for _, m in pairs(new) do marks[#marks + 1] = m end
end
vh.on("player_spawned", function() placeMarks(true) end)      -- a load took them off the map

-- The nearest place of a list and whether you stand at it (on the map and about the same height).
local function nearestOf(list)
  local me = myPed()
  if not me then return end
  local p = posOf(me)
  local best, bestD
  local bestZ
  for _, h in ipairs(list) do
    local d, z = flat(p, h), h.z
    local door = owned[h.id] and doors[keyOf(h)] and arrival(h)
    if door and flat(p, door) < d then d, z = flat(p, door), door.z end
    if not bestD or d < bestD then best, bestD, bestZ = h, d, z end
  end
  local reach = best and owned[best.id] and (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) ~= 0 and NEAR or DOOR
  return best, bestD, best and bestD <= reach and math.abs(p.z - bestZ) <= NEAR_UP
end

local function buy()
  local h, d, at = nearestOf(LIST)
  if not h then return end
  if not at then return vh.notify("Homes: the nearest one for sale is " .. far(d) .. " away (" .. h.name .. ")") end
  if owned[h.id] then return vh.notify("Homes: " .. h.name .. " is already yours") end
  estate.buy(h, nil, n("PED::IS_PED_ON_FOOT", myPed()) and posOf(myPed()) or nil)
end
local function gain(h, price, at)                 -- bought: by the agency, once the money is there
  local k = keyOf(h)
  owned[h.id], paid[k], doors[k] = true, price, at and not h.land and flat(at, h) <= NEAR and at or nil
  if h.land then empty[k] = true; vh.store.set("empty", empty) end      -- first of all it is for you; let out only when you say so
  vh.store.set("owned", owned)
  vh.store.set("paid", paid)
  vh.store.set("doors", doors)
  placeMarks()
  deed(h)
end
local function lose(h)                            -- sold, or taken by the bank
  local k = keyOf(h)
  extras[k], bought[k], paid[k], doors[k], empty[k] = nil, nil, nil, nil, nil
  if people then people.sold(k) end
  for what, t in pairs({extras = extras, bought = bought, paid = paid, doors = doors, empty = empty}) do vh.store.set(what, t) end
  estate.lost(k)
  if h.id then
    owned[h.id] = nil
    vh.store.set("owned", owned)
  else
    for i, s in ipairs(spots) do
      if s == h then table.remove(spots, i); break end
    end
    vh.store.set("spots", spots)
  end
  placeMarks()
end
-- What an older save does not turn back is written down (receipts.lua): what it cost, and how the home was before.
local receipts                                    -- nil without stage.lua
local function written(how, ...) if receipts then receipts[how](...) end end
local PARTS = {extras = extras, bought = bought, paid = paid, doors = doors, empty = empty}
local function copy(v) if type(v) ~= "table" then return v end local t = {} for k, x in pairs(v) do t[k] = copy(x) end return t end
local function byKey(k) for _, h in ipairs(all()) do if keyOf(h) == k then return h end end end
local function snap(k)                            -- all that is noted about a home of yours
  local h = byKey(k)
  if not h then return end
  local s = {k = k, spot = not h.id and {name = h.name, x = h.x, y = h.y, z = h.z} or nil, more = copy(estate.parts(k))}
  for what, t in pairs(PARTS) do s[what] = copy(t[k]) end
  return s
end
local function bring(s)                           -- a home as it was then; false: there is no room for it
  if not byKey(s.k) then
    if s.spot then
      if #spots >= MAX_SPOTS then return false end
      spots[#spots + 1] = copy(s.spot)
      vh.store.set("spots", spots)
    else
      owned[s.k] = true
      vh.store.set("owned", owned)
    end
  end
  for what, t in pairs(PARTS) do t[s.k] = copy(s[what]); vh.store.set(what, t) end
  estate.parts(s.k, copy(type(s.more) == "table" and s.more or {}))
  placeMarks()
end
local function lastSafe(h)                        -- there is money in the safe, and no other home of yours has one
  if safe <= 0 or not has(h, "safe") then return false end
  for _, o in ipairs(mine()) do if o ~= h and has(o, "safe") then return false end end
  return true
end

local function buySpot()
  if #spots >= MAX_SPOTS then return vh.notify("Homes: you have " .. MAX_SPOTS .. " spots of your own - sell one first") end
  local me = myPed()
  if not me or not n("PED::IS_PED_ON_FOOT", me) then return vh.notify("Homes: get out and stand where your home should be") end
  if wanted(me) then return vh.notify("Homes: not while the police are after you") end
  local p = posOf(me)
  for _, h in ipairs(mine()) do
    if flat(p, h) < 50 then return vh.notify("Homes: " .. h.name .. " is right here already") end
  end
  vh.ask_text("Name of this home", "My place " .. (#spots + 1), function(text)
    if not text or #text == 0 then return end
    local ok, why = vh.cash_take(SPOT_PRICE)
    if not ok then return vh.notify("Homes: not bought - " .. why) end
    vh.emit("expense", {from = "home", what = "a home", sum = SPOT_PRICE})
    spots[#spots + 1] = {name = text:sub(1, 32), x = p.x, y = p.y, z = p.z}
    vh.store.set("spots", spots)
    placeMarks()
    deed(spots[#spots])
    written("bought", "home", SPOT_PRICE, spots[#spots].name, {id = keyOf(spots[#spots])}, "home-" .. keyOf(spots[#spots]))
    vh.notify("Homes: " .. spots[#spots].name .. " is yours for $" .. SPOT_PRICE .. " - welcome home")
  end)
end

local function sell()
  local h, _, at = nearestOf(mine())
  if not h or not at then return vh.notify("Homes: stand at one of your homes to sell it") end
  if estate.booked(keyOf(h)) then return vh.notify("Homes: one moment, the bank is busy") end      -- a sale of it may be on its way: nothing is paid twice
  if lastSafe(h) then return vh.notify("Homes: empty the safe first, $" .. safe .. " are in it") end
  if estate.loanOf(keyOf(h)) then return vh.notify("Homes: there is a mortgage on it - sell it in the app Homes on your phone") end
  if worth(h) > QUICK then return vh.notify("Homes: this one is worth more than that - sell it in the app Homes on your phone") end
  local back = math.min(5000, worth(h) // 2)
  local ok, why = vh.cash_add(back)
  if not ok then return vh.notify("Homes: not sold - " .. why) end
  estate.record(h, back)
  written("sold", "sold", back, h.name, {id = keyOf(h), before = snap(keyOf(h))}, "home-" .. keyOf(h))
  lose(h)
  vh.emit("income", {from = "home", what = "a home", sum = back, kind = "sale"})
  vh.notify("Homes: " .. h.name .. " sold for $" .. back)
end

-- The money for a retired home, in parts of up to $5,000 (the game's pay-in), as far as the wallet ($20,000) takes it.
local function refund()
  if owed <= 0 then return vh.notify("Homes: nothing to give back") end
  if busy then return end
  busy = true
  vh.after(0, function()
    local paid = 0
    while owed > 0 do
      local part = math.min(5000, owed)
      local ok, why = vh.cash_add(part)
      if not ok then
        vh.notify("Homes: $" .. paid .. " back, $" .. owed .. " still to come - " .. why .. " (use the row again later)")
        break
      end
      vh.emit("untaxed", {amount = part, what = "money back for a home"})
      owed, paid = owed - part, paid + part
      vh.store.set("owed", owed)
      vh.wait(2500)  -- the game books each pay-in before the next
    end
    if owed == 0 then vh.notify("Homes: $" .. paid .. " back in your wallet") end
    busy = false
  end)
end

local couch
local sofa, sofaAt = nil, 0                       -- a friend lets you sleep there ("sofa" of Friends, told every ten seconds)
vh.on("sofa", function(_, v)
  local on = type(v) == "table" and v.on == true and tonumber(v.x) and tonumber(v.y) and tonumber(v.z)
  sofa, sofaAt = on and {x = v.x + 0.0, y = v.y + 0.0, z = v.z + 0.0, name = type(v.name) == "string" and v.name:sub(1, 40) or "a friend"} or nil, vh.ticks()
end)
couch = function() return sofa and vh.ticks() - sofaAt < 30000 and sofa or nil end
local noSleep                                   -- why you cannot sleep just now (from stage.lua), or nil
local cell = false                               -- the police hold you ("custody"): nobody walks out of a cell by a key of this mod
vh.on("custody", function(_, v) cell = type(v) == "table" and v.on == true end)
vh.on("player_spawned", function() cell = false end)
local function whyStay()                         -- what keeps you from going home
  if vh.has("mission") and vh.mission() == true then return "Homes: not in a mission" end
  if cell then return "Homes: not while the police hold you" end
  local me = myPed()
  if not me then return "Homes: not now" end
  if wanted(me) then return "Homes: not while the police are after you" end
  if not n("PED::IS_PED_ON_FOOT", me) then return "Homes: get out of the vehicle first" end
end
local function goHome()
  if busy then return end
  if vh.has("mission") and vh.mission() == true then return vh.notify("Homes: not in a mission") end
  if cell then return vh.notify("Homes: not while the police hold you") end
  local ready, all = {}, mine()
  for _, x in ipairs(all) do if arrival(x) then ready[#ready + 1] = x end end
  local h, d = nearestOf(ready)
  local roof = false
  for _, x in ipairs(all) do if not x.land then roof = true end end
  local s = not roof and couch()                  -- no home of your own: the sofa
  if s then h, d = s, flat(s, posOf(myPed())) end
  if not h and all[1] then return vh.notify("Homes: " .. all[1].name .. " - the keys still wait at the door, go there once") end
  if not h then return vh.notify("Homes: you have no home yet - walk up to one for sale (green marker) or buy a spot") end
  local why = whyStay()
  if why then return vh.notify(why) end
  local to = s or arrival(h)
  local fare = cfg.fare and d > 100 and math.max(5, math.floor(d / 100)) or 0
  busy = true
  vh.after(0, function()
    if phoneUp() then
      vh.notify("Homes: put your phone away, then you go home")
      for _ = 1, 60 do if not phoneUp() then break end vh.wait(250) end
      if phoneUp() then busy = false; return end
      local no = whyStay()                       -- up to fifteen seconds have passed: a mission, a cell, a car
      if no then busy = false; return vh.notify(no) end
    end
    if fare > 0 then
      local ok, why = vh.cash_take(math.min(200, fare))
      if not ok then busy = false; return vh.notify("Homes: no taxi - " .. why) end
      vh.emit("expense", {from = "home", what = "a taxi home", sum = math.min(200, fare), kind = "way"})
    end
    vh.emit("going_home", {from = "home", how = "home"})      -- whoever is with you says good night first
    vh.wait(250)
    vh.dim(1, 800, fare > 0 and string.format("A taxi takes you home, $%d ...", math.min(200, fare)) or "Going home ...")
    vh.wait(900)
    putAt({x = to.x, y = to.y, z = to.z})
    if fare > 0 then passTime(math.max(5, math.min(120, math.floor(d / 200)))) end
    vh.wait(1000)
    vh.dim(0, 800)
    busy = false
  end)
end

-- ------------------------------------------------------------------------------------------- furniture, kitchen, cabinet, safe
local function here()                            -- the home of yours you stand at
  local h, _, at = nearestOf(mine())
  if h and at then return h end
  vh.notify("Homes: stand at one of your homes")
end
local function lodging()                         -- the motel room that is yours for the night, while you are in it (motels.lua)
  local more = estate and estate.more
  return more and more.motels and more.motels.inside() or nil
end
local function furnish(e, there)                  -- there: chosen on the phone, else the home you stand at
  local h = there or here()
  if not h then return end
  if has(h, e[1]) then return vh.notify("Homes: " .. h.name .. " has that already") end
  local ok, why = vh.cash_take(e[3])
  if not ok then return vh.notify("Homes: not bought - " .. why) end
  vh.emit("expense", {from = "home", what = e[2], sum = e[3]})
  local k = keyOf(h)
  written("bought", "change", e[3], e[2] .. ", " .. h.name, {id = k, before = snap(k)})
  extras[k] = type(extras[k]) == "table" and extras[k] or {}
  extras[k][e[1]] = true
  vh.store.set("extras", extras)
  vh.notify("Homes: " .. e[2] .. " for " .. h.name .. ". " .. e[4])
end
local function today() return estate.stage and estate.stage.day() or n("CLOCK::GET_CLOCK_DAY_OF_MONTH") end      -- the running day: the day of the month comes round again
local function daily(what, text)                 -- a home with that thing, not used today
  local h = here()
  if not h then return end
  if not has(h, what) then return vh.notify("Homes: " .. h.name .. " has no " .. text) end
  local k = keyOf(h) .. "." .. what
  if used[k] == today() then return vh.notify("Homes: that was all for today") end
  return h, function() used[k] = today(); vh.store.set("used", used) end
end
-- One kitchen, not two: with Needs on, what you cook comes out of its larder. FN gets its answer, or nil: then it is as without Needs.
local asking, asks = nil, 0
local function larder(fn)
  if cfg.larder == false or not (vh.better and vh.better.running("needs")) then return fn() end
  if asking then return end
  asks = asks + 1
  local a = {id = "home" .. asks, fn = fn}
  asking = a
  vh.after(600, function() if asking == a then asking = nil; fn() end end)
  vh.emit("larder_ask", {from = "home", id = a.id})
end
vh.on("larder", function(_, v)
  local a = asking
  if type(v) == "table" and a and v.id == a.id then asking = nil; a.fn(v) end
end)
local function toast(h)                          -- once a day, and the kitchen is still yours when you come back with groceries
  local k = keyOf(h) .. ".toast"
  if used[k] == today() then return vh.notify("Homes: the fridge is empty, and the bread is gone, too") end
  used[k] = today()
  vh.store.set("used", used)
  vh.emit("fed", {food = 0.2, drink = 0.1, kind = "snack", what = "toast"})
  vh.notify("Homes: the fridge is empty. Toast it is")
end
local function eat()
  local h, done = daily("kitchen", "kitchen")
  if not h then return end
  larder(function(a)
    if a and not a.ok then return toast(h) end
    done()
    local what = a and type(a.what) == "string" and a.what:sub(1, 40) or nil
    vh.emit("fed", {food = 0.7, drink = 0.6, kind = "cooked", what = what or "a warm meal at home"})
    if what then vh.emit("cooked", {from = "home", what = what}) end      -- a friend beside you eats, too
    vh.notify(what and "Homes: " .. what .. ", from your own kitchen" or "Homes: a warm meal at home")
  end)
end
local function shower()
  if wanted(myPed()) then return vh.notify("Homes: not while the police are after you") end
  if not lodging() and not here() or busy then return end
  busy = true
  vh.after(0, function()
    vh.dim(1, 700, "Under the shower ...")
    vh.wait(1800)
    n("PED::CLEAR_PED_BLOOD_DAMAGE", myPed())
    n("PED::CLEAR_PED_ENV_DIRT", myPed())
    vh.emit("washed", {})
    vh.dim(0, 700)
    busy = false
  end)
end
local function takeMedicine()
  if not vh.has("give_item") then return vh.notify("Homes: this needs a newer menu") end
  local h, done = daily("cabinet", "medicine cabinet")
  if not h then return end
  local ok, why = vh.give_item(GAUZE, 2)
  if not ok then return vh.notify("Homes: nothing taken - " .. tostring(why)) end
  done()
  vh.emit("medicine", {cold = 24})
  vh.after(2500, function() vh.give_item(PAINKILLERS, 1) end)   -- the game books one after the other
  vh.notify("Homes: two Gauze and Painkillers from the cabinet")
end
local function atSafe()
  local h = here()
  if h and has(h, "safe") then return h end
  if h then vh.notify("Homes: " .. h.name .. " has no safe") end
end
local function putIn()
  if not atSafe() then return end
  local sum = math.floor(math.min(cfg.amount, vh.cash() or 0, SAFE_MAX - safe))
  if sum < 1 then return vh.notify("Homes: nothing to put in") end
  local ok, why = vh.cash_take(sum)
  if not ok then return vh.notify("Homes: not put in - " .. why) end
  vh.emit("untaxed", {amount = -sum, what = "the safe at home"})      -- still yours: neither spent nor, later, earned
  safe = safe + sum
  vh.store.set("safe", safe)
  written("bought", "safe", sum, "Put into the safe", {sum = sum})
  vh.notify("Homes: $" .. sum .. " put in, $" .. safe .. " in the safe")
end
local function takeOut()
  if not atSafe() then return end
  local sum = math.floor(math.min(cfg.amount, 5000, safe))
  if sum < 1 then return vh.notify("Homes: the safe is empty") end
  local ok, why = vh.cash_add(sum)
  if not ok then return vh.notify("Homes: not taken out - " .. why) end
  vh.emit("untaxed", {amount = sum, what = "the safe at home"})
  safe = safe - sum
  vh.store.set("safe", safe)
  written("sold", "safe", sum, "Taken out of the safe", {sum = -sum})
  vh.notify("Homes: $" .. sum .. " taken out, $" .. safe .. " left")
end
local dogAt = -1e9                               -- when the mod Pet dog last said that the dog is at home: every minute, so two without a word mean no
vh.on("dog_home", function(_, v) if type(v) == "table" then dogAt = v.on == true and vh.ticks() or -1e9 end end)
local function dogWatches() return vh.ticks() - dogAt <= 120000 end
local function burglars(p)                       -- once a day: a safe in a home without an alarm, while you are far away
  if safe < 100 or cfg.burglars == 0 then return end
  local roll, dog = math.random(100), dogWatches()
  if dog and math.random(100) > 30 then return end      -- a dog at home: 70 % fewer
  local function gone(h)
    local lost, who = math.floor(safe * (0.1 + math.random() * 0.2)), nil
    if dog then lost = lost // 2 elseif people then lost, who = people.shout(h, lost) end      -- it barks: they take what lies on top
    lost = estate.robbed(h, lost)                  -- cameras, and the insurance
    safe = safe - lost
    vh.store.set("safe", safe)
    vh.notify("Homes: burglars at " .. h.name .. "! $" .. lost .. " are gone from the safe. " .. (dog and "Your dog barked, half of it is still there" or who and who .. " next door drove them off, half of it is still there" or "An alarm keeps them away"))
  end
  for _, h in ipairs(mine()) do
    if has(h, "safe") and not has(h, "alarm") and p and flat(p, h) > NEAR and roll <= cfg.burglars * (people and people.risk(h) or 1) then
      if flat(p, h) > 200 then return gone(h) end
      if people and people.break_in(h, function() gone(h) end) then return end      -- you are close enough to catch them
    end
  end
end

-- Walking up to a home shows its price (or welcomes you) once.
local shown = {}
local nextWorth, nextMarks = 0, 0
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 1000
  if now >= nextWorth then                         -- the Economy mod takes property tax for them
    nextWorth = now + 10000
    local value, count, sorts = 0, 0, {}
    for _, h in ipairs(all()) do
      value = value + worth(h)
      local k = h.kind or "spot"
      sorts[k] = (sorts[k] or 0) + 1
      if not h.land then count = count + 1 end
    end
    vh.emit("homes", {value = value, count = count, kinds = sorts})
  end
  if now >= nextMarks then nextMarks = now + 20000; if cfg.sale and not busy then placeMarks() end end      -- the nearest ones change on the way
  local h, d, at = nearestOf(LIST)
  if h then
    if at and not shown[h.id] then
      shown[h.id] = true
      if owned[h.id] and h.land then vh.notify("Homes: " .. h.name:gsub(" %(.*%)$", "") .. " - this is yours")
      elseif owned[h.id] then vh.notify("Homes: welcome home - rest here or sell it on the Homes page")
      else vh.notify("Homes: " .. h.name .. " is for sale: $" .. estate.price(h) .. " (Homes page)") end
    elseif d > NEAR * 2 then
      shown[h.id] = nil
    end
  end
end)

-- ---------------------------------------------------------------------------------------------------- the agency
do
  local function taken(h)                        -- by the bank; "last": no roof is left (land is no home)
    if lastSafe(h) then                          -- your only safe: what is in it is yours, and you could not get at it any more
      local sum = safe
      safe = 0
      vh.store.set("safe", safe)
      estate.owe(sum, "What was in the safe")
    end
    lose(h)
    local last = not h.land
    for _, o in ipairs(mine()) do if not o.land then last = false end end
    vh.emit("home_lost", {from = "home", name = (h.name:gsub(" %(.*%)$", "")), last = last})
  end
  local H = {taken = taken, larder = larder, toast = toast, list = LIST, spot = SPOT_PRICE, extras = EXTRAS, mine = mine, all = all, keyOf = keyOf, has = has, worth = worth, letWorth = letWorth, far = far, gain = gain, lose = lose, lastSafe = lastSafe, placeMarks = placeMarks, door = arrival,
    actions = {eat = eat, shower = shower, medicine = takeMedicine, put = putIn, take = takeOut}}
  H.furnish = function(e, h) furnish(e, h) end
  H.dog, H.putAt, H.phoneUp = dogWatches, putAt, phoneUp
  H.owned, H.cfg, H.safe, H.busy = function() return owned end, function() return cfg end, function() return safe end, function() return busy end
  H.wanted = function() local p = myPed(); return p and wanted(p) end
  H.paid = function(h) return tonumber(paid[keyOf(h)]) or h.price or SPOT_PRICE end
  H.furniture = function(h) return worth(h) - H.paid(h) end
  H.let = function(h) return not empty[keyOf(h)] end
  H.setLet = function(h, on) empty[keyOf(h)] = not on or nil; vh.store.set("empty", empty) end
  H.invest = function(h, sum) paid[keyOf(h)] = H.paid(h) + sum; vh.store.set("paid", paid) end
  H.labour = function(caption, minutes, done)     -- a dark screen, the clock moves on, then DONE
    if busy then return done() end
    busy = true
    vh.after(0, function()
      vh.dim(1, 800, caption)
      vh.wait(2400)
      passTime(minutes)
      done()
      vh.dim(0, 800)
      busy = false
    end)
  end
  H.setDoor = function(h, at) doors[keyOf(h)] = {x = at.x, y = at.y, z = at.z}; vh.store.set("doors", doors); placeMarks() end
  H.withRooms = withRooms
  estate = load(vh.read_file("estate.lua"), "=estate")()(vh, H)
  if withRooms then withRooms.begin(estate, H); vh.every(1000, withRooms.tick) end
  local nextLook = 0
  vh.on_frame(function()
    local now = vh.ticks()
    if now >= nextLook then nextLook = now + 400; estate.tick(now) end
    estate.draw()
  end)
  estate.actions = H.actions
  H.workshop = estate.workshop
  local text = vh.every and vh.has("read_file") and vh.read_file("stage.lua")
  local stage, more = text and load(text, "=stage"), text and load(vh.read_file("people.lua") or "", "=people")
  if stage and more then
    H.at = function() local h, _, at = nearestOf(mine()); return at and h or nil end
    H.owe = estate.owe
    H.rentIn = function(sum) if estate.rentIn then estate.rentIn(sum) end end
    local S = stage()(vh, "home")
    noSleep = function()
      if S.down() then return "not while you lie on the ground" end
      if S.engaged() == "custody" then return "not while the police hold you" end      -- on the way to the station
      if S.working() then return "first finish the job you are doing" end
    end
    people = more()(vh, H, S)
    H.people = people                              -- estate.lua may ask it
    estate.extend(S, people)
    H.snap = snap
    H.building, H.keepWorks = estate.building, estate.keepWorks
    estate.stage = S
    local lowlie = load(vh.read_file("low.lua") or "", "=low")
    H.low = lowlie and lowlie()(vh, H, S, people)
    people.low = H.low                            -- wanted, and behind your own door (low.lua)
    H.written = written
    receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, "home", S, {
      home = {
        has = function(d)                         -- or it went in part exchange later: that brings it back first
          for _, e in ipairs(receipts.list) do if e.kind == "swap" and e.open and type(e.data.before) == "table" and e.data.before.k == d.id then return true end end
          return byKey(d.id) ~= nil
        end,
        undo = function(d) local h = byKey(d.id) if h then lose(h) end end,
      },
      swap = {has = function(d) return byKey(d.id) ~= nil end, undo = function(d)
        if type(d.before) == "table" and bring(d.before) == false then return false end
        local h = byKey(d.id)
        if h then lose(h) end
      end},
      sold = {undo = function(d)
        if type(d.before) ~= "table" or bring(d.before) == false then return false end
        estate.unsold(byKey(d.before.k))
      end},
      change = {has = function(d) return byKey(d.id) ~= nil end, undo = function(d) if byKey(d.id) and type(d.before) == "table" then bring(d.before) end end},      -- furniture, builders, a loan
      safe = {has = function(d) return d.sum < 0 or safe > 0 end, undo = function(d)
        safe = math.max(0, math.min(SAFE_MAX, safe - d.sum))
        vh.store.set("safe", safe)
      end},
    })
  end
end

placeMarks()
vh.on("places_ask", function()                   -- Map markers lists your homes and those for sale, and leads there
  local list = {}
  local land = {}                                -- by themselves: who asks for "Homes" wants to know where you live
  for _, h in ipairs(all()) do local to = h.land and land or list; to[#to + 1] = {name = h.name, x = h.x, y = h.y, z = h.z} end
  local me = myPed()
  for _, h in ipairs(estate.forSale(me and posOf(me), 10)) do list[#list + 1] = {name = "For sale: " .. h.name:gsub(" %(.*%)$", ""), x = h.x, y = h.y, z = h.z} end
  vh.emit("places", {from = "Homes", list = list})
  if #land > 0 then vh.emit("places", {from = "Properties", list = land}) end
end)
-- Rent: somebody lives in your homes while you are out. Every game day at noon each home you do not stand at pays.
local rentDay, rentTotal = vh.store.get("rent_day", -1), vh.store.get("rent_total", 0)
estate.rentIn = function(sum) rentTotal = rentTotal + sum; vh.store.set("rent_total", rentTotal) end
-- A day's rent wants 40 minutes of play since the last one: who sleeps through a week finds no week's rent. Normal days are twice as long.
local rentLived = math.max(0, math.min(1, tonumber(vh.store.get("rent_lived", 1)) or 1))
vh.every(20000, function() if rentLived < 1 and not vh.paused() then rentLived = math.min(1, rentLived + 20 / 2400); vh.store.set("rent_lived", rentLived) end end)
local function rentStep()
  local day, hour = n("CLOCK::GET_CLOCK_DAY_OF_MONTH"), n("CLOCK::GET_CLOCK_HOURS")
  if rentDay == -1 then rentDay = day; vh.store.set("rent_day", day) end
  if day == rentDay or hour < 12 then return end
  rentDay = day
  vh.store.set("rent_day", day)
  local sum, old, me = 0, 0, myPed()             -- old: what tenants pay back of an open debt. It is no rent of today
  local p = me and posOf(me)
  burglars(p)
  estate.day()
  if people then people.day() end
  if people and people.doorstep then people.doorstep.day() end
  if cfg.rent == 0 then estate.settle(0) return end
  for _, h in ipairs(all()) do
    if p and (h.land or flat(p, h) > 100) and not empty[keyOf(h)] and not estate.works(h) then
      local base = math.floor(letWorth(h) * cfg.rent / 100 * (estate.limited and estate.limited() and 0.8 or 1))
      local pay, back = base, 0
      if people and not h.land then pay, back = people.rent(h, base, rentLived) end
      sum, old = sum + estate.rentFrom(h, pay), old + back
    elseif h.land and estate.stranger then sum = sum + estate.stranger(h)      -- not let out: somebody may still be there for some days
    end
  end
  if people then people.open() end
  local all = math.floor(math.min(5000, sum) * rentLived + 0.001)
  if rentLived < 1 then vh.log(string.format("home: rent for %d %% of a day", rentLived * 100 // 1)) end
  rentLived = 0
  vh.store.set("rent_lived", 0)
  sum = estate.settle(all) + old                   -- running costs first
  if sum < 1 then
    if all > 0 then vh.notify("Homes: the rent went into the running costs - $" .. all) end
    return
  end
  if sum <= 5000 and vh.cash_add(sum) then       -- more at a time the wallet does not take: that goes into the account
    vh.emit("income", {from = "home", what = "rent", sum = sum, kind = "rent"})
    vh.notify("Homes: the rent came in - $" .. sum)
  else estate.owe(sum, "Rent", "rent") end         -- a full wallet: into the account, or later
  rentTotal = rentTotal + sum
  vh.store.set("rent_total", rentTotal)
end
vh.every(5000, function() if (not busy or estate.wait and estate.wait.running()) and not (vh.has("mission") and vh.mission() == true) then rentStep() end end)      -- a mission first: noon waits

-- ---------------------------------------------------------------------------------------------------- sleep
local TIMES = {{"2 hours", 2}, {"4 hours", 4}, {"8 hours", 8}, {"12 hours", 12}, {"Until 07:00", nil, 7}, {"Until 20:00", nil, 20}}
local PLACES = {                                -- how good an hour there is, and what you read about it
  bed = {1.25, "in your own good bed"}, home = {1.0, "at home"}, indoors = {0.9, "under a roof"}, car = {0.75, "in the car"},
  street = {0.6, "in the street"}, rain = {0.35, "in the rain"}, sofa = {0.95, "on a friend's sofa"}, motel = {1.0, "in your motel room"}, camper = {1.0, "in your camper van"},
}
local TIRED = 18 * 60                           -- minutes awake until you hear about it
local bed                                        -- the Sleep page's settings
local nights = vh.store.get("nights", 0)
local slept = vh.store.get("slept", 0)          -- hours in all
local awake = vh.store.get("awake", 0)          -- minutes since the last sleep
-- Someone fighting you within 40 m keeps you awake.
local function threatened(me)
  for _, p in ipairs(vh.nearby_people(40, 24)) do
    if not n("ENTITY::IS_ENTITY_DEAD", p) and n("PED::IS_PED_IN_COMBAT", p, me) then return true end
  end
  return false
end
local van                                         -- the camper van you stand at or sit in (part Camper van says so every second)
vh.on("camper_near", function(_, v) if type(v) == "table" and tonumber(v.x) and tonumber(v.y) then van = {x = v.x, y = v.y, at = vh.ticks()} PLACES.camper[1] = math.max(0.5, math.min(1.1, tonumber(v.good) or 1)) end end)
local function place(me)
  if van and vh.ticks() - van.at < 4000 and flat(van, posOf(me)) <= 10 then return "camper" end
  if n("PED::GET_VEHICLE_PED_IS_USING", me, false) then return "car" end
  if lodging() then return "motel" end
  local h, _, at = nearestOf(mine())
  if h and at then return has(h, "bed") and "bed" or "home" end
  local s = couch()
  if s and flat(s, posOf(me)) <= NEAR then return "sofa" end
  if (n("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0) ~= 0 then return "indoors" end
  return (n("MISC::GET_RAIN_LEVEL") or 0) > 0.15 and "rain" or "street"
end
local function planned()                        -- minutes, by the settings
  local h, m = n("CLOCK::GET_CLOCK_HOURS"), n("CLOCK::GET_CLOCK_MINUTES")
  local t = TIMES[bed.hours] or {"", bed.own}
  if t[2] then return t[2] * 60 end
  local left = (t[3] * 60 - h * 60 - m) % 1440
  return left < 60 and left + 1440 or left      -- 06:40 with "until 07:00": the next day
end

-- The morning report: every mod may answer "day_ask" with "day_line" {from, text}. Rows of the Sleep page keep it.
local REPORT = {"Body", "Wounds", "Money", "Business", "Street", "Friends", "Homes", "Ideas"}
local report, rentBefore = {}, vh.store.get("report_rent", 0)
vh.on("day_line", function(_, v)
  if type(v) ~= "table" or type(v.from) ~= "string" or type(v.text) ~= "string" or v.from == "" then return end
  local t = v.text
  if #t > 160 then t = t:sub(1, 160):gsub("[\xC0-\xFF][\x80-\xBF]*$", "") end      -- no half character
  report[v.from:sub(1, 30)] = t
end)
local KNOWN = {}
for _, k in ipairs(REPORT) do KNOWN[k] = true end
local function others()                          -- whoever else has something to say, always in the same order
  local list = {}
  for k in pairs(report) do if not KNOWN[k] then list[#list + 1] = k end end
  table.sort(list)
  return list
end
-- As many lines as fit into MOST bytes, the rest of them in a second list.
local function fits(list, most)
  local take, rest, size = {}, {}, 0
  for _, t in ipairs(list) do
    if size + #t + 2 <= most then take[#take + 1], size = t, size + #t + 2 else rest[#rest + 1] = t end
  end
  return table.concat(take, ". "), rest
end
vh.on("day_ask", function(_, v)                   -- the overview on the Better Life panel; the report below counts by itself
  if type(v) == "table" and v.peek and #mine() > 0 then vh.emit("day_line", {from = "Homes", text = #mine() .. (safe > 0 and ", $" .. safe .. " in the safe" or "")}) end
end)
local function morning()                         -- -> the lines, most important first; the ideas last
  report = {}
  local homes
  if #mine() > 0 then
    homes = string.format("%d, rent since last time $%d", #mine(), math.max(0, rentTotal - rentBefore))
    rentBefore = rentTotal
    vh.store.set("report_rent", rentBefore)
  end
  local plans = vh.better and vh.better.running("planner")
  vh.emit("day_ask", {from = "home", ideas = plans and bed.ideas and true or nil})      -- Planner puts its ideas in here instead of a note of its own
  vh.wait(plans and 2200 or 1500)
  report.Homes = homes      -- last: the overview may ask in that time as well, and its short line took the rent away (seen on 2026-12-25)
  if people and bed.ideas and not plans then report.Ideas = table.concat(people.ideas({safe = safe}), ", ") end      -- Planner has its own
  local list = {}
  local function add(k) if report[k] then list[#list + 1] = k .. ": " .. report[k] end end
  for _, k in ipairs(REPORT) do if k ~= "Ideas" then add(k) end end
  for _, k in ipairs(others()) do add(k) end
  add("Ideas")
  if #list > 0 then vh.log("morning report: " .. table.concat(list, " | ")) end
  return list
end
local function greet(list)                       -- one note; what does not fit stands on the Sleep page
  if #list > 0 then vh.note{title = "Good morning", text = (fits(list, 300)), seconds = 14} end
end

local function sleep()
  if busy then return end
  local me = myPed()
  if not me or n("ENTITY::IS_ENTITY_DEAD", me) then return end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 then return vh.notify("Sleep: not while the police are after you") end
  if vh.has("mission") and vh.mission() == true then return vh.notify("Sleep: not in a mission") end
  if cell then return vh.notify("Sleep: not while the police hold you") end      -- a sentence runs by the prison's own clock: this one would only move the game's
  local why = noSleep and noSleep()
  if why then return vh.notify("Sleep: " .. why) end
  if threatened(me) then return vh.notify("Sleep: not while someone is fighting you") end
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if car and n("ENTITY::GET_ENTITY_SPEED", car) > 1.0 then return vh.notify("Sleep: stop the vehicle first") end
  busy = true
  vh.after(0, function()
    local where = place(me)
    local good, words = bed.places and PLACES[where][1] or 1, PLACES[where][2]
    local rough = where == "street" or where == "rain"
    local minutes = planned()
    vh.emit("going_home", {from = "home", how = "sleep"})
    vh.wait(250)
    if bed.lie and people and where ~= "car" and where ~= "camper" and people.lying(true) then people.settled(12000) end      -- a setting of the Sleep page
    vh.dim(1, 1500, string.format("Sleeping %s ...", words))
    if where ~= "car" and not car then hold(me, true) end     -- lying down upstairs, some fell through the floor (seen in the game)
    vh.wait(2500)
    local woken = rough and minutes >= 120 and math.random(100) <= bed.woken
    if woken then minutes = math.floor(minutes * (0.3 + math.random() * 0.4)) end
    passTime(minutes)
    local hours = minutes / 60
    me = myPed()
    if me and not n("ENTITY::IS_ENTITY_DEAD", me) then
      local full, now = n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false), n("ENTITY::GET_ENTITY_HEALTH", me)
      local health = bed.by_hours and math.min(full, math.floor(now + full * hours * good / 8)) or full   -- eight good hours heal everything
      if health > now then n("ENTITY::SET_ENTITY_HEALTH", me, health, nil, false, false) end
    end
    vh.emit("slept", {from = "home", hours = hours * good, good = good, place = where})
    nights, slept = nights + 1, slept + math.floor(hours + 0.5)
    awake = math.max(0, awake - minutes * good * 2.5)   -- about eight good hours make up for a long day
    vh.store.set("nights", nights)
    vh.store.set("slept", slept)
    vh.store.set("awake", awake)
    local robbed
    if rough and me and math.random(100) <= bed.robbed then
      local sum = math.random(2, 12) * 10
      if vh.cash_take(sum) then robbed = sum; vh.emit("untaxed", {amount = -sum, what = "stolen"}); vh.emit("expense", {from = "home", what = "stolen from you", sum = sum, kind = "lost", free = true}) end      -- no purchase: no sales tax on it
    end
    vh.wait(1200)
    if held then hold(held, false) end
    if people then people.lying(false, true) end
    vh.dim(0, 1500)
    busy = false
    local clock = string.format("%02d:%02d", n("CLOCK::GET_CLOCK_HOURS"), n("CLOCK::GET_CLOCK_MINUTES"))
    if woken then vh.notify(string.format("Somebody woke you after %.1f hours, it is %s", hours, clock))
    else vh.notify(string.format("Slept %d hours %s, it is %s", math.floor(hours + 0.5), words, clock)) end
    if robbed then vh.notify("Someone went through your pockets while you slept: $" .. robbed .. " are gone") end
    local list = bed.report and morning() or {}
    if bed.begin and people and people.doorstep and (where == "bed" or where == "home") then
      vh.wait(500)
      local h, _, at = nearestOf(mine())         -- the question of the day carries the report: one thing to read, not two
      local text, rest = fits(list, 225)
      if h and at and people.doorstep.morning(h, text, (fits(rest, 160)), {lines = list, slept = string.format("%d hours", math.floor(hours + 0.5))}) then return end
    end
    greet(list)
  end)
end
vh.on("camper_sleep", function() if van and vh.ticks() - van.at < 4000 then sleep() end end)      -- the bed of your camper van: this same sleep
-- A night somewhere else: a hotel, a tent, a hospital bed. Whoever sent "slept" has slept already; here it counts, and has a morning.
vh.on("slept", function(_, v)
  if type(v) ~= "table" or v.from == "home" or bed.away == false or busy then return end
  local hours = tonumber(v.hours) or 0
  if hours < 3 or hours > 48 then return end
  awake = math.max(0, awake - hours * 60 * 2.5)
  vh.store.set("awake", awake)
  if not bed.report then return end
  vh.after(4000, function()                       -- they still have the screen dark
    for _ = 1, 30 do
      if busy then return end
      if not people or people.free() then return greet(morning()) end
      vh.wait(1000)
    end
  end)
end)

-- how long you have been up, by the game's clock
local lastMinute
local told = false
local function up()
  if busy then return end
  local now = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
  local step = lastMinute and (now - lastMinute) % 1440 or 0
  lastMinute = now
  if step > 0 and step < 30 then                -- a jump is a sleep, a load or a mission
    local before = awake
    awake = math.min(awake + step, 4320)
    if math.floor(awake / 60) ~= math.floor(before / 60) then vh.store.set("awake", awake) end
  end
  if awake < TIRED then told = false
  elseif bed.remind and not told then
    told = true
    vh.notify(string.format("You have been up for %d hours. Time to sleep", math.floor(awake / 60)))
  end
end
estate.up = up                                   -- also for the test, which can't wait two days
vh.every(4000, up)
do                                                -- wait.lua: the clock runs on while you stand there. Minutes awake, all of them
  local text = estate.stage and vh.read_file("wait.lua")
  estate.wait = text and load(text, "=wait")()(vh, estate.stage, {
    passTime = passTime, fighting = threatened, cell = function() return cell end, busy = function() return busy end, hold = function(on) busy = on end,
    passed = function(minutes)
      awake = math.min(awake + minutes, 4320)
      vh.store.set("awake", awake)
      lastMinute = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
    end})
end

local function rest()                            -- the same sleep, but only at home
  local h, _, at = nearestOf(mine())
  if not lodging() and (not h or not at) then return vh.notify("Homes: you can rest at one of your homes") end
  sleep()
end
estate.actions.rest = rest

local page = vh.page("Homes")
page:section("Status")
page:status("Your homes", function() return #mine() end)
page:status("Nearest home of yours", function() local h, d = nearestOf(mine()); return h and (h.name .. ", " .. far(d)) or "none yet" end)
page:status("Nearest for sale", function()
  local h, d = nearestOf(estate.forSale())
  return h and (h.name .. ", " .. far(d)) or "all sold"
end)
page:status("Homes for sale", function() return #estate.forSale() end)
page:status("Rent so far", function() return "$" .. rentTotal end)
if people and people.low then page:status("Lying low", people.low.text) end
page:section("At home")
page:action("Go home (nearest of mine)", goHome)
page:action("Rest at home", rest)
page:help("Stand at one of your homes. How long: on the Sleep page.")
page:action("Eat at home", eat)
page:help("Once a day, in a home with a kitchen. Fills hunger and thirst of the Needs mod.")
if people and people.doorstep then
  page:action("Spend the evening at home", function() local h, _, at = nearestOf(mine()); people.doorstep.evening(at and h or nil) end)
  page:help("In testing. Once a day from 18:00 on: cook, music, sit outside, call somebody or go to bed. Loud music at night annoys the neighbours.")
end
page:action("Take a shower", shower)
page:help("Washes off dirt and blood, in the game and for the Needs mod. A night at home does it too.")
page:action("Open the medicine cabinet", takeMedicine)
page:help("Once a day: two Gauze and one pack of Painkillers go into your bag.")
page:section("Safe")
page:status("In the safe", function() return "$" .. safe end)
page:status("Your dog", function() return dogWatches() and "watches your home, 70 % fewer burglars" or "does not watch your home" end)
page:help("With the mod Pet dog: a dog you send home watches it. If burglars come all the same it barks, and they take less.")
page:action("Put money in", putIn)
page:action("Take money out", takeOut)
page:help("The amount is set below; the game pays out $5,000 at a time. The safe belongs to this mod: an older save does not change it.")
if people then
  local function at() local h, _, close = nearestOf(mine()); return close and h or nil end
  page:section("Tenants and neighbours")
  page:status("Lives here", function() return people.status(at()) end)
  page:action("Find a tenant for this home", function() people.seek(here()) end)
  page:help("Three people ask for it. Good references pay on time, no references offer more and may not pay. Without a choice it is let as usual. Your tenants are in Contacts on your phone.")
  page:status("Next door", function() return people.around(at()) end)
  page:help("They ask for small things and remember them. Friendly ones drive burglars off, take your groceries in, bring soup and give their word for you. Loud tenants and late parties annoy them, a friendly word helps.")
  page:action("Have guests over ($60)", function() people.party(here()) end)
  page:help("Once a day, good for the nerves. Press it again to send them home. After 22:00 the neighbours mind.")
  page:action("Put the furniture where I stand", function() people.arrange(here()) end)
  page:help("Switched off until you turn it on below: sofa, table, lamp and more in the style you choose, in front of you. Moving it costs nothing.")
  local other = estate and estate.more and estate.more.resident
  if other then page:section("Who lives here") other.rows(page, at) end
end
if estate.more and estate.more.shelter then
  page:section("Animals")
  page:status("Your animals", function() return estate.more.shelter.status() end)
  page:action("Call my animals", function() estate.more.shelter.call() end)
  page:help("The shelter is in the app Homes on your phone, on the page of each home: pets for every home, larger animals for a garden or a plot of land.")
end
page:section("Furnish the home I am at")
page:status("It has", function()
  local h, _, at = nearestOf(mine())
  if not h or not at then return "you are not at home" end
  local list = {}
  for _, e in ipairs(EXTRAS) do if has(h, e[1]) then list[#list + 1] = e[2]:lower() end end
  return #list > 0 and table.concat(list, ", ") or "nothing yet"
end)
for _, e in ipairs(EXTRAS) do
  page:action(e[2] .. " ($" .. e[3] .. ")", function() furnish(e) end)
  page:help(e[4] .. " Half of it counts when you sell.")
end
local function decorate()                        -- decor_edit.lua: place things yourself
  local e = estate.more and estate.more.decor_edit
  local why = not e and "furniture is missing" or not e.begin and "the list of furniture is missing" or e.begin and e.begin() or nil
  if why then vh.notify("Homes: " .. why:sub(1, 1):lower() .. why:sub(2)) end
end
page:section("Furniture you place yourself")
page:status("Things in this home", function()
  local d = estate.more and estate.more.decor
  local ped = myPed()
  local h, k = nil, nil
  if d and ped then h, k = d.near(posOf(ped)) end
  return not h and "you are not at home" or #d.live(k) .. " of " .. d.MOST
end)
page:action("Furnish this home", decorate)
page:help("In testing. A camera at your home and a list of real furniture: put it where you like, turn it, hang it up, take it back. You stand still meanwhile, time goes on. Enter or Esc ends it. Layouts, files and older furnishings: in the app Homes, on the page of the home.")
page:section("Buy and sell")
page:action("Go and see the nearest one for sale", function() local h = nearestOf(estate.forSale()); if h then estate.view(h) end end)
page:help("All of them, with prices, mortgages and offers, are in the app Homes on your phone.")
page:action("Buy the home I am standing at", buy)
page:help("Green marker on the map: for sale. The price comes out of your wallet.")
page:action("Make this spot my home ($" .. SPOT_PRICE .. ")", buySpot)
page:help("Anywhere on foot, up to " .. MAX_SPOTS .. " spots of your own. A home is the spot at its door: buildings stay as the game has them, many cannot be entered.")
page:action("Sell this home", sell)
page:help("Half its worth back, at most $5,000. Empty the safe first. A dear home, or one with a mortgage, is sold in the app Homes.")
if owed > 0 then page:action("Get my money back for a home no longer for sale", refund) end
for _, h in ipairs({table.unpack(LIST, 1, 4)}) do page:status(h.name, function() return owned[h.id] and "yours" or "$" .. estate.price(h) end) end
cfg = page:settings({
  {id = "rent", label = "Rent each day", section = "Settings", min = 0, max = 10, step = 1, default = 2, unit = "%",
   help = "Every game day at noon each home you are not at pays this share of its price. 0 switches it off."},
  {id = "amount", label = "Safe: how much at a time", min = 100, max = 5000, step = 100, default = 1000, unit = "$"},
  {id = "burglars", label = "Burglars, chance a day", min = 0, max = 20, step = 1, default = 5, unit = "%",
   help = "Only a safe in a home without an alarm, while you are away: 10 to 30 % of the money. 0 switches them off."},
  {id = "fare", label = "Going home is a taxi ride", default = false, help = "ON: it costs $1 per 100 m (at least $5, at most $200) and takes some time. OFF: free and at once."},
  {id = "sale", label = "Homes for sale on the map", default = true, help = "The twelve nearest and those you remembered in the app."},
  {id = "with_rooms", label = "Homes with rooms, in testing", default = false, help = "Houses whose rooms you can walk into, by the game's own files. Nobody has tried them yet: a door may stay shut and a floor may be missing. Those the story keeps shut are left out. OFF: they are gone again, only what is yours stays."},
  {id = "motels", label = "Motel rooms to let", default = true, help = "In testing. Five real rooms in three motels: pay at the door, and the room is yours for 24 hours of the game's clock. They are on the map and in the app Homes. Never in a mission."},
  {id = "signs", label = "Signs over homes, how far", min = 0, max = 300, step = 25, default = 150, unit = "m", help = "Name, price and distance over homes for sale and your own. 0 switches them off."},
  {id = "key", label = "Key at the door", default = true, help = "At a home for sale: look at the offer and buy. At your own: sleep, eat, shower, safe."},
  {id = "doors", label = "Real doors", default = true, help = "Where the game has a real door with a lock, it opens for you: at homes of yours, and at a viewing. Behind you it is locked again."},
  {id = "private", label = "My home is private", default = true, help = "Stars that begin inside your own home go away: the police take owners for burglars. Stars you bring along stay."},
  {id = "low", label = "Lie low", default = true, help = "Wanted, and behind your own door or alone in a room: the stars go one by one. Did an officer see you go in, somebody knocks first. Leaving, shooting or being seen ends it. In testing."},
  {id = "low_time", label = "Lie low: time for each star", min = 30, max = 600, step = 30, default = 120, unit = "s", help = "At the door of a home you cannot enter it takes half as long again."},
  {id = "market", label = "Prices move", default = true, help = "Every game day at noon the market goes up or down a little. OFF: always the listed price."},
  {id = "faults", label = "Hidden faults and upkeep", default = true, help = "Homes can have faults a survey finds, they wear, and they cost a little every day. Motel rooms do not. OFF: as before, no upkeep at all."},
  {id = "rivals", label = "Other buyers and forced sales", default = true, help = "Somebody may want a home you marked, and now and then the court sells one. OFF: nobody is ever faster than you."},
  {id = "people", label = "People at my homes", default = true, help = "Tenant, neighbour, guests and a burglar stand there in person, one or two at a time. OFF: only messages. In testing."},
  {id = "larder", label = "Cook from my larder", default = true, help = "With Needs: eating at home takes what is in its kitchen. Nothing there: toast. OFF: a meal a day out of nothing, as before. In testing."},
  {id = "pals", label = "My friends come to my party", default = true, help = "With the mod Friends: up to two of them stand there, and you can talk to them. OFF: people from the street, as before. In testing."},
  {id = "furniture", label = "Furniture I can see", default = false, help = "Up to seven things around the spot you choose. In testing: they may stand in a wall."},
  {id = "decor_cost", label = "Furniture costs money", default = true, help = "For the furniture you place yourself: one bill when you are done. OFF: new things are free and bring nothing when you sell them."},
  {id = "decor_back", label = "Selling furniture brings", min = 0, max = 100, step = 5, default = 50, unit = "%", help = "Of what you paid. What you placed and took back before the bill costs nothing at all."},
  {id = "decor_far", label = "Furniture stands from how far", min = 40, max = 200, step = 10, default = 80, unit = "m", help = "It is put up when you come this near to your home, and taken away when you are gone."},
  {id = "decor_room", label = "Furniture belongs to the room", default = false, help = "In testing: things in a room of the game are told which room it is. Only if they are missing or dark indoors."},
  {id = "site", label = "The builders' things I can see", default = false, help = "In testing: ladder, planks and paint stand beside the door while a firm works there. They may stand in a wall."},
  {id = "mate", label = "Show them in the house", default = false, help = "In testing: whoever lives with you (Who lives here) stands and walks there in person. OFF: only notes and messages."},
  {id = "style", label = "Furniture style", options = {"Plain ($600)", "Cosy ($1800)", "Elegant ($4500)"}, default = 1},
  {id = "animals", label = "Animals at my homes", default = true, help = "In testing. Nothing happens until you take one in at the shelter, in the app Homes. OFF: they are gone from sight, and still yours."},
  {id = "animals_in", label = "Pets in each home", min = 1, max = 3, step = 1, default = 1, help = "The yard has room for six more."},
  {id = "animals_far", label = "Animals: how far away I see them", min = 30, max = 120, step = 10, default = 60, unit = "m", help = "Further away they do not exist, and cost nothing."},
  {id = "animals_yard", label = "The yard brings something", default = false, help = "Hens that were fed lay one egg each a day, at noon, for the kitchen of Needs."},
}, function(id)
  if id == "sale" then placeMarks() elseif id == "motels" and estate.more and estate.more.motels then estate.more.motels.marks() elseif id == "with_rooms" and withRooms then withRooms.set(cfg.with_rooms) end
end)
if withRooms then withRooms.set(cfg.with_rooms) end
placeMarks()
page:section("Keys")
page:key("home", "Go home", nil, goHome)
if estate.more and estate.more.shelter then page:key("animals", "Call my animals", nil, function() estate.more.shelter.call() end) end
page:key("decor", "Furnish this home", nil, decorate)

page = vh.page("Sleep")
local names = {}
for i, t in ipairs(TIMES) do names[i] = t[1] end
names[#names + 1] = "My own hours"
page:section("Status")
page:status("It is", function() return string.format("%02d:%02d", n("CLOCK::GET_CLOCK_HOURS"), n("CLOCK::GET_CLOCK_MINUTES")) end)
page:status("You would wake at", function()
  local at = (n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES") + planned()) % 1440
  return string.format("%02d:%02d", at // 60, at % 60)
end)
page:status("You would sleep", function()
  local me = myPed()
  local p = me and PLACES[place(me)]
  return p and p[2] .. (bed.places and string.format(", %d %% as good", math.floor(p[1] * 100 + 0.5)) or "") or "-"
end)
page:status("Awake for", function() return string.format("%d hours", math.floor(awake / 60)) end)
page:status("Slept so far", function() return string.format("%d times, %d hours", nights, slept) end)
page:section("Morning report")
for _, k in ipairs(REPORT) do page:status(k, function() return report[k] or "-" end) end
page:status("Everything else", function()
  local list = {}
  for _, k in ipairs(others()) do list[#list + 1] = k .. ": " .. report[k] end
  return #list > 0 and table.concat(list, ". ") or "-"
end)
page:help("After you wake up: what the other parts have to tell. A mod that is off tells nothing.")
page:section("Sleep")
page:action("Sleep now", sleep)
page:help("Not while you are wanted, in a fight or driving. In a parked car it works too. With Needs, sleeping fills the rest bar.")
if estate.wait then
  page:section("Wait")
  page:status("Waiting until", function() return estate.wait.till() or "-" end)
  page:action("Wait ...", estate.wait.key)
  page:help("In testing. 15 minutes, some hours, until morning, noon, evening or midnight, or until the next date: the clock runs on fast in front of your eyes, wherever you stand or sit, also in a parked car. The same key, a step away, danger or a hurt stops it. It is no sleep: you get hungry and tired.")
end
bed = page:settings({
  {id = "hours", label = "How long", section = "Settings", options = names, default = 3},
  {id = "own", label = "My own hours", min = 1, max = 24, step = 1, default = 6, unit = "h", help = "Used when \"How long\" is set to My own hours."},
  {id = "places", label = "Where I sleep matters", default = true, help = "Your own home counts full (a good bed more), a building 90 %, a car 75 %, the street 60 %, in the rain 35 %."},
  {id = "by_hours", label = "Heal by the hours slept", default = false, help = "ON: eight good hours heal everything, a nap only a little. OFF: any sleep heals everything."},
  {id = "report", label = "Morning report", default = true, help = "After each sleep: food and cold, wounds, money and open bills, your name in the street, rent."},
  {id = "away", label = "Nights away from home count", default = true, help = "Three hours and more in a hotel, a tent or a hospital bed: you are rested, and get the same report. In testing."},
  {id = "begin", label = "Choose how the day begins", default = true, help = "After a night at one of your homes: coffee, stretching, breakfast next door, or straight out."},
  {id = "ideas", label = "Three ideas for the day", default = true, help = "At the end of the morning report."},
  {id = "lie", label = "Lie down before I sleep", default = false, help = "In testing: you lie down for a moment before the screen goes dark. If the game does not do it, you sleep as before."},
  {id = "remind", label = "Tell me when I have been up too long", default = false, help = "After 18 hours of the game's clock."},
  {id = "woken", label = "Risk of being woken in the street", min = 0, max = 50, step = 5, default = 10, unit = "%"},
  {id = "robbed", label = "Risk of being robbed in the street", min = 0, max = 50, step = 5, default = 0, unit = "%",
   help = "Asleep outside, not in a car: someone may take $20 to $120 from your wallet. 0 % switches it off."},
  {id = "wait_app", label = "Wait: an app on my phone", default = true, help = "The same choice as with the key. OFF: only the key and the row above."},
}, function(id) if id == "wait_app" and estate.wait then estate.wait.app(bed.wait_app) end end)
page:section("Keys")
page:key("sleep", "Sleep now", "NUMPAD7", sleep)
if estate.wait then
  page:key("wait", "Wait, or stop waiting", nil, estate.wait.key)
  estate.wait.app(bed.wait_app)
end
-- On the phone (Phone apps): somebody who drives you home, and the homes for sale in the browser.
vh.on("contacts_ask", function()
  if #mine() == 0 then return end
  local list = {{id = "taxi", name = "Taxi home", sub = "To the nearest home of yours", acts = {
    {act = "home", text = "Take me home", right = cfg.fare and "$1 per 100 m" or "free", confirm = cfg.fare and "Drive home? The fare is $1 per 100 m, at least $5 and at most $200." or nil,
     why = busy and "You are on the way" or nil}}}}
  vh.emit("contacts", {from = "home", list = people and people.contacts(list) or list})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= "home" then return end
  if people and v.id ~= "taxi" and v.act ~= "home" then people.act(v.id, v.act) else goHome() end
end)
vh.on("docs_ask", function()
  local list = {}
  for i, h in ipairs(all()) do
    local k, value = keyOf(h), worth(h)
    local pays = math.min(5000, math.floor(letWorth(h) * cfg.rent / 100))
    local fields = {{"Owner", "You"}, {"Number", "G-" .. string.format("%04d", i * 17 + value % 9000)}, {"Price", "$" .. math.floor(tonumber(paid[k]) or h.price or SPOT_PRICE)}, {"Worth now", "$" .. value}}
    if type(bought[k]) == "string" then fields[5] = {"Bought", bought[k]} end
    if estate.address(k) then fields[#fields + 1] = {"Your address", "yes"} end
    local loan = estate.loanOf(k)
    if loan then fields[#fields + 1] = {"Mortgage", string.format("$%d, %d days to go", loan.left + loan.open, loan.days)} end
    local items = {{kind = "card", paper = true, text = "Deed", sub = h.name, right = "yours", tone = "good", fields = fields},
      {kind = "text", text = h.land and "Yours is the ground and the right to use it. The place stays as the game has it, and many buildings cannot be entered." or "The home is the spot at its door. The building stays as the game has it, and many cannot be entered."},
      {kind = "text", text = h.land and "It is sold in the app Homes, through the agent or by yourself." or "Sold, it brings half its worth, $5,000 at most. For that you have to stand at it."},
      {kind = "section", text = "Rent"},
      {kind = "text", text = cfg.rent > 0 and "Each day at noon it pays you its rent while you are more than 100 m away. All homes together pay $5,000 a day at most, and a day's rent wants 40 minutes of play." or "It is not let: the rent is switched off in the settings."}}
    if cfg.rent > 0 then items[#items + 1] = {text = "Rent a day", sub = cfg.rent .. " % of what it is worth", right = "$" .. pays, tone = "good"} end
    items[#items + 1] = {kind = "section", text = "What is in it"}
    local any = h.land
    if any then items[#items] = nil end            -- nothing to furnish
    for _, e in ipairs(EXTRAS) do if has(h, e[1]) then any = true; items[#items + 1] = {text = e[2], sub = e[4], right = "$" .. e[3], tone = "quiet"} end end
    if not any then items[#items + 1] = {kind = "text", text = "Nothing yet. Furniture counts by half its price when you sell."} end
    if has(h, "safe") and not has(h, "alarm") and cfg.burglars > 0 then
      items[#items + 1] = {kind = "text", tone = "warn", text = "A safe without an alarm: while you are away burglars can take 10 to 30 % of what is in it."}
    end
    items[#items + 1] = {text = "Lead me there", act = "way"}
    list[#list + 1] = {id = k, group = "Home", name = "Deed: " .. h.name:gsub(" %(.*%)$", ""), sub = "Worth $" .. value .. (cfg.rent > 0 and ", rent $" .. pays .. " a day" or ""), tone = "good", items = items}
  end
  vh.emit("docs", {from = "home", list = list})
end)
vh.on("doc_do", function(_, v)
  if type(v) ~= "table" or v.from ~= "home" then return end
  for _, h in ipairs(all()) do if keyOf(h) == v.id then vh.emit("guide_to", {name = h.name, x = h.x, y = h.y, z = h.z, from = "Homes"}) end end
end)
vh.on("web_ask", function()
  local ped = myPed()
  if not ped then return end
  local p, items = posOf(ped), {{kind = "text", text = "Homes with a view, and some without. Go there to look at one and to buy it. A choice here leads you to it, all of them are in the app Homes."}}
  for _, h in ipairs(estate.forSale(p, 12)) do items[#items + 1] = {text = h.name, sub = far(flat(p, h)) .. " away", right = "$" .. estate.price(h), act = h.id} end
  vh.emit("web_site", {from = "home", id = "homes", name = "Homes for sale", about = "Buy a home in Leonida", items = items})
end)
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= "home" then return end
  for _, h in ipairs(LIST) do
    if h.id == v.act then
      vh.emit("guide_to", {name = h.name, x = h.x, y = h.y, z = h.z, from = "Homes"})
      return vh.notify("Homes: the way to " .. h.name .. " is shown if the part Map markers is on. A green marker is on the map in any case")
    end
  end
end)
