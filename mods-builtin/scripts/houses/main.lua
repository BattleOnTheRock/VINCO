-- Buy a home: four places in Leonida are for sale, and you can make any spot you like your home. A home is the spot
-- at its door: a home marker on the map, "Go home" from anywhere, and rest there (8 hours, full health). Buildings
-- stay as the game has them - this mod opens no doors, and many buildings of the game cannot be entered.
-- You can sell a home back for half its price (at most $5,000). Built-in mod of VINCO (MIT), off until you switch it
-- on in MODS > Built-in. Ideas from GTA V's "The Savehouse Mod" and "SH-Mod" (buy, sell, rest); no code taken from them.
-- The price is taken from your wallet through the game's own pay-out (the save keeps it). The places are the game's
-- own teleport spots at street level; the game's own safehouses, saving and wardrobes are not changed.
-- 2026-12-19: the Pegassi Residences penthouse is no longer for sale. Its spot is high up in a tower that has hostile
-- guards (in-game test), so whoever bought it gets the full price back (page row).

local HOMES = {
  {id = "starlet", name = "Starlet Motel room (Kelly County)", x = -5339.51, y = 3505.03, z = 67.00, price = 2500},
  {id = "watson", name = "Watson Bay safehouse", x = -4581.84, y = -2945.18, z = 2.40, price = 6000},
  {id = "bayside", name = "Bayside Apartments", x = -383.37, y = 1343.63, z = 5.45, price = 9000},
  {id = "yhotel", name = "Y Hotel (Ocean Beach)", x = 1960.78, y = 1572.10, z = 4.50, price = 14000},
}
local RETIRED = {pegassi = {name = "Pegassi Residences penthouse", price = 19500}}
local SPOT_PRICE, MAX_SPOTS = 5000, 3
local NEAR, NEAR_UP = 30, 15  -- metres on the map, and at most this much higher or lower
local owned = vh.store.get("owned", {})
local spots = vh.store.get("spots", {})  -- your own spots: {name, x, y, z}
local owed = vh.store.get("owed", 0)     -- money still to give back for a retired home
local marks = {}
local busy, nextTick = false, 0

local function n(name, ...) return vh.native(name, ...) end
local function myPed() return n("PLAYER::PLAYER_PED_ID") end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function distText(d) -- metres in the menu's units
  if imperial() then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function far(d) return distText(d) end
local function wanted(me) return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) > 0 end

-- A retired home that was bought: its price is owed back once.
for id, r in pairs(RETIRED) do
  if owned[id] then
    owned[id] = nil
    owed = owed + r.price
    vh.store.set("owned", owned)
    vh.store.set("owed", owed)
    vh.notify("Homes: the " .. r.name .. " is no longer for sale (guards) - get your $" .. r.price ..
      " back on the Buy a home page")
  end
end

-- Every place you own (bought ones and your own spots), with a name and coordinates.
local function mine()
  local list = {}
  for _, h in ipairs(HOMES) do
    if owned[h.id] then list[#list + 1] = h end
  end
  for _, s in ipairs(spots) do list[#list + 1] = s end
  return list
end

local function placeMarks()
  for _, m in pairs(marks) do vh.marker_remove(m) end
  marks = {}
  for _, h in ipairs(HOMES) do
    local m = vh.marker_add({x = h.x, y = h.y, z = h.z}, owned[h.id] and "safehouse" or "objective")
    if m and not owned[h.id] then vh.marker_colour(m, "green") end
    marks[#marks + 1] = m
  end
  for _, s in ipairs(spots) do marks[#marks + 1] = vh.marker_add({x = s.x, y = s.y, z = s.z}, "safehouse") end
end

-- The nearest place of a list and whether you stand at it (on the map and about the same height).
local function nearestOf(list)
  local me = myPed()
  if not me then return end
  local p = posOf(me)
  local best, bestD
  for _, h in ipairs(list) do
    local d = flat(p, h)
    if not bestD or d < bestD then best, bestD = h, d end
  end
  return best, bestD, best and bestD <= NEAR and math.abs(p.z - best.z) <= NEAR_UP
end

local function buy()
  local h, d, at = nearestOf(HOMES)
  if not h then return end
  if not at then return vh.notify("Homes: the nearest one for sale is " .. far(d) .. " away (" .. h.name .. ")") end
  if owned[h.id] then return vh.notify("Homes: " .. h.name .. " is already yours") end
  local ok, why = vh.cash_take(h.price)
  if not ok then return vh.notify("Homes: not bought - " .. why) end
  owned[h.id] = true
  vh.store.set("owned", owned)
  placeMarks()
  vh.notify("Homes: " .. h.name .. " is yours for $" .. h.price .. " - welcome home")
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
    spots[#spots + 1] = {name = text:sub(1, 32), x = p.x, y = p.y, z = p.z}
    vh.store.set("spots", spots)
    placeMarks()
    vh.notify("Homes: " .. spots[#spots].name .. " is yours for $" .. SPOT_PRICE .. " - welcome home")
  end)
end

local function sell()
  local h, _, at = nearestOf(mine())
  if not h or not at then return vh.notify("Homes: stand at one of your homes to sell it") end
  local back = math.min(5000, (h.price or SPOT_PRICE) // 2)
  local ok, why = vh.cash_add(back)
  if not ok then return vh.notify("Homes: not sold - " .. why) end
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
      owed, paid = owed - part, paid + part
      vh.store.set("owed", owed)
      vh.wait(2500)  -- the game books each pay-in before the next
    end
    if owed == 0 then vh.notify("Homes: $" .. paid .. " back in your wallet") end
    busy = false
  end)
end

local function goHome()
  if busy then return end
  local h = nearestOf(mine())
  if not h then return vh.notify("Homes: you have no home yet - walk up to one for sale (green marker) or buy a spot") end
  if wanted(myPed()) then return vh.notify("Homes: not while the police are after you") end
  busy = true
  vh.after(0, function()
    vh.dim(1, 800, "Going home ...")
    vh.wait(900)
    n("ENTITY::SET_ENTITY_COORDS", myPed(), {x = h.x, y = h.y, z = h.z}, false, false, false, false, -1.0)
    vh.wait(1500)
    vh.dim(0, 800)
    busy = false
  end)
end

local function rest()
  if busy then return end
  local h, _, at = nearestOf(mine())
  if not h or not at then return vh.notify("Homes: you can rest at one of your homes") end
  local me = myPed()
  if wanted(me) then return vh.notify("Homes: not while the police are after you") end
  busy = true
  vh.after(0, function()
    vh.dim(1, 1500, "Resting at home ...")
    vh.wait(2500)
    local hour = (n("CLOCK::GET_CLOCK_HOURS") + 8) % 24
    n("CLOCK::SET_CLOCK_TIME", hour, 0, 0, false)
    me = myPed()
    n("ENTITY::SET_ENTITY_HEALTH", me, n("ENTITY::GET_ENTITY_MAX_HEALTH", me, false), nil, false, false)
    vh.wait(1200)
    vh.dim(0, 1500)
    busy = false
    vh.notify(string.format("Homes: you slept 8 hours - it is %02d:00", hour))
  end)
end

-- Walking up to a home shows its price (or welcomes you) once.
local shown = {}
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 1000
  local h, d, at = nearestOf(HOMES)
  if h then
    if at and not shown[h.id] then
      shown[h.id] = true
      if owned[h.id] then vh.notify("Homes: welcome home - rest here or sell it on the Buy a home page")
      else vh.notify("Homes: " .. h.name .. " is for sale: $" .. h.price .. " (Buy a home page)") end
    elseif d > NEAR * 2 then
      shown[h.id] = nil
    end
  end
end)

placeMarks()
local page = vh.page("Buy a home")
page:action("Buy the home I am standing at", buy)
page:action("Make this spot my home ($" .. SPOT_PRICE .. ")", buySpot)
page:action("Rest at home (8 hours, full health)", rest)
page:action("Go home (nearest of mine)", goHome)
page:action("Sell this home (half the price, at most $5,000)", sell)
page:action("My homes", function()
  local names = {}
  for _, h in ipairs(mine()) do names[#names + 1] = h.name end
  vh.notify(#names == 0 and "Homes: none yet" or ("Homes: " .. table.concat(names, ", ")))
end)
if owed > 0 then page:action("Get my money back for a home no longer for sale", refund) end
for _, h in ipairs(HOMES) do page:info(h.name .. ": $" .. h.price) end
page:info("Green marker: for sale. Safehouse marker: yours. Up to " .. MAX_SPOTS .. " spots of your own, $" .. SPOT_PRICE .. " each.")
page:info("A home is the spot at its door: buildings stay as the game has them, many cannot be entered.")
