-- Camper van: a van of yours is a small home. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), own work, a part of Better Life, off until
-- you switch it on. First version, untested in game.
--   which      vans of your own from the part Market ("my_cars"). '78 Journey, '83 Moocher and '95 Trotter are motorhomes (seen on the menu's pictures of
--              them: door, windows and vents on the roof) and ready as they are; a van is fitted out once. That one of them has an inside to walk through
--              is proven nowhere: a night is a dark screen, and you stand beside the van or sit in it
--   it stays   nothing here moves, calls or marks a van. The key is at its side while it is parked and you are on foot
--   sleep      Home and sleep does it when it runs ("camper_near", "camper_sleep"): your hours, health, the morning report. Without it: here
--   the place  Outdoors knows the camp sites, the parks, the permit of the town and your own plots ("camp_site_ask" -> "camp_site"). Elsewhere it is wild
--              camping: free, and in the morning an officer may knock. Beside a home of yours nobody minds
--   the box    things out of your bag, kept for this very van. Sold or swapped: they come back to you. Stolen for good, scrapped or seized: gone
-- Events: "slept", "fed", "calm", "offence", "expense"; hears "my_cars", "garage_gone", "seized", "camp_site", "slept".
-- Nothing with alcohol, smoking or gambling is in here: that is up to the parts that have switches for it.

local ID = "camper"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local cfg, page, receipts = {}, nil, nil
local function n(name, ...) return vh.native(name, ...) end
local function log(...) vh.log("camper: " .. string.format(...)) end
local function say(text) vh.notify("Camper van: " .. text) end

-- room: how many things the box takes; good: what an hour of sleep is worth; price: the fitting out; near: metres from its middle where the key is
local KINDS = {}
for _, m in ipairs({"journey", "moocher", "trotter"}) do KINDS[m] = {room = 30, good = 1.0, price = 0, near = 6} end
for _, m in ipairs({"youga2", "yougaxl", "burrito", "rumpo", "speedo", "shifter"}) do KINDS[m] = {room = 15, good = 0.9, price = 850, near = 4.5} end
local GROUPS = {"food", "health", "tools", "hunting", "loot", "valuables"}      -- of vh.goods: nothing of a story
local MEALS, WARNED = 9, 7                        -- most meals; days a place is remembered
local vans, back, warned                          -- id -> {model, name, fit, box = {{hash, name, n}}, food, nights, state}; things that wait for your bag; {x, y, day}
local function load_()
  local function t(key) local v = vh.store.get(key, {}) return type(v) == "table" and v or {} end
  vans, back, warned = {}, t("back"), t("warned")
  for id, v in pairs(t("vans")) do
    if type(v) == "table" and KINDS[v.model] then
      v.box, v.food, v.nights = type(v.box) == "table" and v.box or {}, math.tointeger(tonumber(v.food)) or 0, math.tointeger(tonumber(v.nights)) or 0
      vans[tostring(id)] = v
    end
  end
end
load_()
local function save() vh.store.set("vans", vans) vh.store.set("back", back) vh.store.set("warned", warned) end
local cars, missing = nil, {}                     -- the last "my_cars", nil: not heard yet; id -> since when it is not on that list
local here                                        -- the van you stand at or sit in: {id, car, e, at, v, prompt}
local site, siteAsk = nil, 0                      -- what Outdoors says about this place: {id, name, park, free, fee, at}
local busy, panel, night, visit = false, nil, nil, nil
local paid = {}                                   -- "van|place|day": the night is paid
local rebuild

local function kind(v) return KINDS[v.model] end
local function hash(text) return math.tointeger(tonumber(text)) end
local function stock(v) local c = 0 for _, i in ipairs(v.box) do c = c + (tonumber(i.n) or 0) end return c end
local function listed(list) local o = {} for i, x in ipairs(list) do if i > 5 then o[i] = "and more" break end o[i] = x.n .. " x " .. x.name end return table.concat(o, ", ") end
local function put(list, i, count) for _, x in ipairs(list) do if x.hash == i.hash then x.n = x.n + count return end end list[#list + 1] = {hash = i.hash, name = i.name, n = count} end
local function drop(list, k, count) list[k].n = list[k].n - count if list[k].n <= 0 then table.remove(list, k) end end
local function entry(car)                         -- the van of this car; a motorhome becomes one by itself
  local v = vans[car.id]
  if not v and KINDS[car.model] and KINDS[car.model].price == 0 then
    v = {model = car.model, name = car.name, fit = true, box = {}, food = 0, nights = 0}
    vans[car.id] = v
    save()
  end
  return v
end

-- ---------------------------------------------------------------- it is not yours any more
local function lost(id, gone, why)
  local v = vans[id]
  vans[id], missing[id] = nil, nil
  if cars then cars[id] = nil end                 -- until the next list, which comes a moment later
  if not v then return end
  log("%s (%s) is gone, %s; in the box %d, meals %d", v.name, v.model, why, stock(v), v.food)
  if here and here.id == id then here = nil end
  if #v.box > 0 then
    if gone then say(v.name .. " is gone, and with it: " .. listed(v.box))
    else
      for _, i in ipairs(v.box) do put(back, i, i.n) end
      say("you took your things out of " .. v.name .. ": " .. listed(v.box))
    end
  elseif v.fit and kind(v).price > 0 then say(v.name .. " is gone. Another van has to be fitted out anew") end
  save()
  rebuild()
end
local GONE = {seized = true, stolen = true, missed = true}
vh.on("garage_gone", function(_, v)
  if type(v) ~= "table" or not vans[tostring(v.id)] then return end
  if v.why == "undone" then vans[tostring(v.id)] = nil if cars then cars[tostring(v.id)] = nil end save() return rebuild() end      -- an older save: you never had it
  lost(tostring(v.id), GONE[v.why] == true, tostring(v.why))
end)
vh.on("seized", function(_, v) if type(v) == "table" and v.id ~= nil and vans[tostring(v.id)] and v.name then lost(tostring(v.id), true, "seized") end end)
vh.on("my_cars", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  local list, some = {}, false
  for _, c in ipairs(v.list) do
    if type(c) == "table" and c.id ~= nil and KINDS[c.model] then
      local id = tostring(c.id)
      list[id] = {id = id, model = c.model, name = tostring(c.name or "Van"):sub(1, 40), state = c.state, x = tonumber(c.x), y = tonumber(c.y), z = tonumber(c.z), area = c.area, home = c.home == true}
      local mine = vans[id]
      if mine and mine.state ~= c.state then
        if c.state == "stolen" and #mine.box > 0 then say(mine.name .. " is stolen, and your things are in it: " .. listed(mine.box))
        elseif c.state == "wreck" and #mine.box > 0 then say(mine.name .. " is a wreck. Your things stay in it until it is repaired. Scrapped, they are gone")
        elseif mine.state == "stolen" and c.state ~= "none" and #mine.box > 0 then say(mine.name .. " is back, and your things are still in it") end
        mine.state, some = c.state, true
      end
    end
  end
  for id in pairs(vans) do if list[id] then missing[id] = nil else missing[id] = missing[id] or vh.ticks() end end
  cars = list
  if some then save() end
  rebuild()
end)
local function give(now)                          -- what waits for your bag, one kind at a time
  local i = back[1]
  if not i then return end
  local k = math.min(10, i.n)
  local ok, why = vh.give_item(hash(i.hash), k)
  if ok then drop(back, 1, k) save() else log("the bag takes nothing now: %s", tostring(why)) end
end

-- ---------------------------------------------------------------- where it stands
local function wild() return not (here and here.car.home) and not (site and (site.free or site.name)) end
local function mission() return vh.mission() ~= false end
local function whyNot()
  local me = S.me()
  if not here or not me then return "go to your van first" end
  if mission() then return "not during a mission" end
  if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return "not while the police are after you" end
  if S.engaged() then return "not now" end
  if S.car(me) and (n("ENTITY::GET_ENTITY_SPEED", S.car(me)) or 0) > 1 then return "stop first" end
end
local function fileName(e)                        -- the game's list says "'95 Trotter (trotter)", the part Market only "trotter"
  local name = tostring(vh.model_name(vh.model_key(e) or 0) or ""):lower()
  return name:match("%(([%w_]+)%)%s*$") or name
end
local function find(car)                          -- the vehicle itself, or nil
  local best, d
  for _, e in ipairs(vh.nearby_vehicles(30, 32)) do
    if fileName(e) == car.model then
      local a = S.far(S.pos(e), car)
      if a < 6 and (not d or a < d) then best, d = e, a end
    end
  end
  return best
end
local function close() if here and here.prompt then vh.note_close(here.prompt) end here = nil end
local menu
local function look(now)                          -- once a second: which van of yours are you at
  local me = S.me()
  if not me or not cars then return close() end
  local p, seat = S.pos(me), S.car(me)
  local found, e
  for _, c in pairs(cars) do
    if (c.state == "parked" or c.state == "you") and c.x and c.y and S.far(p, c) < 25 then
      e = c.state == "you" and seat or find(c)
      if e and (seat == e or not seat) then found = c break end
    end
  end
  if not found then return close() end
  if here and here.id ~= found.id then close() end
  if not here then here, site, siteAsk = {id = found.id}, nil, 0 log("at %s (%s), %s", found.name, found.model, tostring(found.area)) rebuild() end
  here.car, here.e, here.v, here.at, here.seat = found, e, entry(found), S.pos(e), seat == e
  local fit = here.v and here.v.fit
  if fit and not seat and not here.prompt then
    here.prompt = vh.prompt{text = "Camper van", entity = e, radius = kind(here.v).near, on_use = function() menu() end}
  elseif here.prompt and (seat or not fit) then vh.note_close(here.prompt) here.prompt = nil end
  if fit and (seat or S.far(p, here.at) < 8) then
    vh.emit("camper_near", {from = ID, x = p.x, y = p.y, good = kind(here.v).good})
    if now >= siteAsk then
      siteAsk = now + 15000
      vh.emit("camp_site_ask", {from = ID, x = here.at.x, y = here.at.y, z = here.at.z})
    end
  end
  if site and S.far(site.at, here.at) > 60 then site = nil end
end
vh.on("camp_site", function(_, v)
  if type(v) ~= "table" or v["for"] ~= ID or not here or not here.at then return end
  site = {name = type(v.name) == "string" and v.name:sub(1, 60) or nil, park = type(v.park) == "string" and v.park:sub(1, 60) or nil, free = v.free == true, fee = math.max(0, math.tointeger(tonumber(v.fee)) or 0), at = {x = here.at.x, y = here.at.y}}
end)
local function known()                            -- somebody has sent you away from here not long ago
  for _, w in ipairs(warned) do if S.far(w, here.at) < 200 and math.abs(S.day() - (tonumber(w.day) or -99)) <= WARNED then return w end end
end
local function risk()                             -- percent
  if not here or not wild() or cfg.visit == 0 then return 0 end
  local r = cfg.visit
  if site and site.park then r = r * 1.5 end
  if #vh.nearby_people(60, 24) >= 6 then r = r * 2 end
  if known() then r = r + 40 end
  return math.min(95, math.floor(r + 0.5))
end
local function ground()
  if not here then return "you are not at your van" end
  if here.car.home then return "beside your home, nobody minds" end
  if site and site.free then return "you may stand here, no fee" end
  if site and site.name then return site.name .. ", $" .. site.fee .. " a night" end
  return "wild, the police look in with " .. risk() .. " %"
end
local function token() return here.id .. "|" .. (site and site.name or "") .. "|" .. S.day() end

-- ---------------------------------------------------------------- the night
local function beside(right, ahead) return n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", here.e, {x = right, y = ahead, z = 0}) end
local function fined(q, sum)
  local ok, why = vh.cash_take(sum)
  if not ok then say("not paid: " .. tostring(why)) return false end
  vh.emit("expense", {from = ID, what = "wild camping", sum = sum, kind = "law"})
  say("$" .. sum .. ", and you may finish your coffee")
  return true
end
local function knock()                            -- in the morning, from a timer
  if visit or not here or mission() or S.room() == 0 then return end
  local park = site and site.park
  local at = beside(-2.6, 0.5)
  local p = S.pos(S.me())
  local q, why = S.person{model = park and {"s_m_x_aa_parkranger_00", "s_f_x_aa_parkranger_00"} or "s_m_x_ca_policeambient_00", at = at, heading = math.atan(-(p.x - at.x), p.y - at.y), pose = "arms", name = park and "The ranger" or "Officer", stay = 90000,
    gone = function() visit = nil if panel then vh.note_close(panel) panel = nil end end}
  if not q then return log("nobody knocks: %s", tostring(why)) end
  visit = q
  n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", q.ped, true)
  local spot, again, sum = {x = here.at.x, y = here.at.y, day = S.day()}, known() ~= nil, S.cost(60)
  log("%s knocks at %s", q.name or "somebody", S.area())
  panel = vh.talk{ped = q.ped, name = park and "The ranger" or "Officer", level = again and 1 or 2, seconds = 45, text = again and "You again. I told you that you can't sleep here." or "Good morning. You can't spend the night here.", options = {
    {id = "pay", text = "What does it cost me?", right = "$" .. sum}, {id = "tired", text = "I was too tired to drive on", why = again and "That was last time" or nil}, {id = "no", text = "I am not doing any harm"}}, on_answer = function(id, why)
    panel = nil
    if visit ~= q then return end
    if not id and why ~= "timeout" and why ~= "closed" then return S.leave(q, "over", "walk") end      -- a scene came between: you have refused nothing (until 2026-12-31 it was written down)
    warned[#warned + 1] = spot
    while #warned > 12 do table.remove(warned, 1) end
    save()
    if id == "tired" and math.random(100) <= 60 then S.leave(q, "over", "walk") return say("they let it go this time. Not here again") end
    if (id == "pay" or id == "tired") and fined(q, sum) then return S.leave(q, "over", "walk") end
    vh.emit("offence", {id = ID .. S.minute(), from = ID, what = "Sleeping in a van in a public place", grade = 1, seen = "officer", evidence = 70, who = "you", fine = S.cost(90), area = S.area(), day = S.day()})
    say("they write it down and go. The bill comes later")
    S.leave(q, "over", "walk")
  end}
  if not panel then S.leave(q, "over", "walk") end
end
local function woke(hours)                        -- the night is over
  local w = night
  night = nil
  if not w or not vans[w.id] then return end
  if hours >= 3 then vans[w.id].nights = vans[w.id].nights + 1 save() rebuild() end
  log("slept %.1f hours in %s, a visit with %d %%", hours, vans[w.id].name, w.risk)
  if hours >= 2 and math.random(100) <= w.risk then
    vh.after(5000, function()                     -- the screen is light again, and the morning report has been read
      for _ = 1, 20 do
        if not here then return end
        if S.free() and not busy then return knock() end
        vh.wait(1000)
      end
    end)
  end
end
vh.on("slept", function(_, v)
  if type(v) == "table" and v.from == "home" and v.place == "camper" and night then woke((tonumber(v.hours) or 0) / math.max(0.1, tonumber(v.good) or 1)) end
end)
local function passTime(minutes)
  local before = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
  local want = (before + minutes) % 1440
  n("CLOCK::ADD_TO_CLOCK_TIME", minutes // 60, minutes % 60, 0)
  local off = (n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES") - want) % 1440
  if off > 3 and off < 1437 then n("CLOCK::SET_CLOCK_TIME", want // 60, want % 60, 0, false) end
end
local function threatened(me)
  for _, p in ipairs(vh.nearby_people(40, 24)) do if S.alive(p) and n("PED::IS_PED_IN_COMBAT", p, me) then return true end end
  return false
end
local function sleep()
  local why = whyNot() or busy and "one thing after the other" or nil
  if why then return say(why) end
  if threatened(S.me()) then return say("not while someone is fighting you") end
  local fee = site and site.name and not site.free and not here.car.home and not paid[token()] and site.fee or 0
  if fee > 0 then
    local ok, no = vh.cash_take(fee)
    if not ok then return say("the camp site wants its fee first: " .. tostring(no)) end
    paid[token()] = true
    vh.emit("expense", {from = ID, what = "Camp site", sum = fee})
    say("$" .. fee .. " into the box at the post")
  end
  night = {id = here.id, risk = risk(), at = vh.ticks()}
  if vh.better and vh.better.running("home") then return vh.emit("camper_sleep", {from = ID}) end
  busy = true
  local v = here.v
  vh.after(0, function()
    local hour = S.hour()
    local minutes = (hour >= 21 or hour < 5) and ((7 - hour) % 24) * 60 or 120
    vh.dim(1, 1500, "Sleeping in your camper van ...")
    vh.wait(2500)
    local me = S.me()
    if not me or not S.alive(me) or mission() then vh.dim(0, 500) busy, night = false, nil return end
    passTime(minutes)
    vh.emit("slept", {from = ID, hours = minutes / 60 * kind(v).good, good = kind(v).good, place = "camper"})
    vh.wait(1000)
    vh.dim(0, 1500)
    busy = false
    say(string.format("%d hours of sleep", minutes // 60))
    woke(minutes / 60)
  end)
end

-- ---------------------------------------------------------------- what you do there
local function cook()
  local why = whyNot() or busy and "one thing after the other" or nil
  if why then return say(why) end
  local v, id, me = here.v, here.id, S.me()
  if v.food <= 0 then return say("nothing left to cook. Provisions are on the page") end
  busy = true
  if not here.seat then S.pose(me, "squat") end
  say("it takes a moment")
  vh.after(8000, function()
    busy = false
    local mine = S.me()
    if mine and not S.car(mine) then S.still(mine) end
    if not here or here.id ~= id or vans[id] ~= v or v.food <= 0 then return end
    v.food = v.food - 1
    save()
    vh.emit("fed", {food = 0.55, drink = 0.2, kind = "cooked"})
    vh.emit("calm", {by = 0.08})
    say("warm food from the stove in the van")
    rebuild()
  end)
end
local function inBag()                            -- up to eight kinds of things you carry
  local out, inv = {}, n("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", S.me())
  if not inv or inv == 0 then return out end
  for _, group in ipairs(GROUPS) do
    for _, i in ipairs(vh.goods(group) or {}) do
      local c = #out < 8 and math.tointeger(tonumber((n("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", inv, i.hash, false)))) or 0
      if c > 0 then out[#out + 1] = {hash = string.format("0x%X", i.hash), name = tostring(i.name):sub(1, 40), n = c} end
    end
  end
  return out
end
local box
local function store()                            -- out of the bag, one kind after the other
  local v, list = here.v, inBag()
  if #list == 0 then return say("your bag holds nothing that fits in here") end
  local options = {}
  for i, x in ipairs(list) do options[i] = {id = tostring(i), text = x.name, right = tostring(x.n)} end
  panel = vh.talk{name = "The box in the van", text = "Put what into it? " .. kind(v).room - stock(v) .. " more fit in.", options = options, seconds = 40, on_answer = function(id)
    panel = nil
    local x = list[tonumber(id or "") or 0]
    if not x or not here or here.v ~= v then return end
    local k = math.min(10, x.n, kind(v).room - stock(v))
    if k < 1 then return say("the box is full") end
    local ok, why = vh.take_item(hash(x.hash), k)
    if not ok then return say("that did not work: " .. tostring(why)) end
    put(v.box, x, k)
    save() rebuild()
    say(k .. " x " .. x.name .. " into the box")
    vh.after(300, function() if here and here.v == v and not panel then box() end end)
  end}
end
function box()
  local why = whyNot()
  if why then return say(why) end
  if panel then return end
  local v, options = here.v, {}
  for i, x in ipairs(v.box) do if i <= 7 then options[i] = {id = tostring(i), text = "Take out: " .. x.name, right = tostring(x.n)} end end
  options[#options + 1] = {id = "in", text = "Put something in", why = stock(v) >= kind(v).room and "It is full" or nil}
  options[#options + 1] = {id = "no", text = "Close it"}
  panel = vh.talk{name = "The box in the van", text = stock(v) == 0 and "It is empty." or stock(v) .. " of " .. kind(v).room .. " places are taken.", options = options, seconds = 40, on_answer = function(id)
    panel = nil
    if not here or here.v ~= v then return end
    if id == "in" then return store() end
    local i = tonumber(id or "")
    local x = i and v.box[i]
    if not x then return end
    local k = math.min(10, x.n)
    local ok, no = vh.give_item(hash(x.hash), k)
    if not ok then return say("that did not work: " .. tostring(no)) end
    local name = x.name
    drop(v.box, i, k)
    save() rebuild()
    say(k .. " x " .. name .. " into your bag")
    vh.after(300, function() if here and here.v == v and not panel then box() end end)
  end}
end
local function dress()                            -- the menu's own wardrobe studio
  local why = whyNot()
  if why then return say(why) end
  local ok, no = vh.row("Look", "Wardrobe studio")
  if not ok then say("the wardrobe does not open: " .. tostring(no)) end
end
function menu()
  local why = whyNot()
  if why then return say(why) end
  if busy or panel or visit then return end
  local v = here.v
  if not v or not v.fit then return end
  local fee = site and site.name and not site.free and not here.car.home and not paid[token()] and site.fee or 0
  panel = vh.talk{name = v.name, text = here.car.home and "Your van stands beside your home. What now?" or site and (site.free or site.name) and "A good place for the night. What now?" or "Nobody has allowed you to stand here. What now?", seconds = 30, options = {
    {id = "sleep", text = "Sleep", right = fee > 0 and "$" .. fee or nil}, {id = "cook", text = "Cook something", right = v.food .. " left", why = v.food <= 0 and "Buy provisions on the page" or nil},
    {id = "box", text = "Things in the box", right = stock(v) .. " / " .. kind(v).room}, {id = "dress", text = "Change clothes"}, {id = "no", text = "Nothing"}}, on_answer = function(id)
    panel = nil
    if id == "sleep" then sleep() elseif id == "cook" then cook() elseif id == "box" then vh.after(200, box) elseif id == "dress" then dress() end
  end}
end

-- ---------------------------------------------------------------- the page
local function pay(sum, what)
  local ok, why = vh.cash_take(sum)
  if not ok then say("not bought: " .. tostring(why)) return false end
  vh.emit("expense", {from = ID, what = what, sum = sum})
  return true
end
local function fitOut()
  local why = whyNot()
  if why then return say(why) end
  if here.v and here.v.fit then return say("it has all of that already") end
  local c = here.car
  local sum = S.cost(KINDS[c.model].price)
  if not pay(sum, "fitting out a van") then return end
  vans[c.id] = vans[c.id] or {model = c.model, name = c.name, box = {}, food = 0, nights = 0}
  vans[c.id].fit = true
  receipts.bought("fit", sum, "Fitting out " .. c.name, {id = c.id})
  save()
  say(c.name .. " has a bed, a stove and a box now, for $" .. sum)
  rebuild()
end
local function provisions()
  local why = whyNot()
  if why then return say(why) end
  local v = here.v
  if not v or not v.fit then return say("fit the van out first") end
  if v.food + 3 > MEALS then return say("the cupboard is full") end
  local sum = S.cost(24)
  if not pay(sum, "provisions") then return end
  receipts.bought("food", sum, "Provisions", {id = here.id, meals = 3})
  v.food = v.food + 3
  save()
  rebuild()
end
receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
  fit = {has = function(d) return vans[d.id] ~= nil and vans[d.id].fit == true end, undo = function(d)
    local v = vans[d.id]
    if v then for _, i in ipairs(v.box) do put(back, i, i.n) end vans[d.id] = nil save() rebuild() end
  end},
  food = {has = function(d) return vans[d.id] ~= nil and vans[d.id].food > 0 end, undo = function(d) local v = vans[d.id] if v then v.food = math.max(0, v.food - (tonumber(d.meals) or 0)) save() rebuild() end end},
})
page = vh.page("Camper van")
local priced, wanted
local function build()
  priced, wanted = S.cost(1000), false
  page:clear()
  page:section("The van beside you")
  page:status("Your van", function() if not cars then return "the part Market apps tells which vans are yours" end return here and here.car.name .. (here.v and here.v.fit and "" or ", not fitted out") or "none near you" end)
  page:status("This place", ground)
  page:status("Meals", function() return here and here.v and tostring(here.v.food) or "-" end)
  page:status("In the box", function() return here and here.v and stock(here.v) .. " of " .. kind(here.v).room or "-" end)
  page:action("What to do at the van", function() menu() end)
  page:help("The same as the key at its side. It also works from the seat, when the van stands still.")
  if here and not (here.v and here.v.fit) then
    page:action("Fit it out, $" .. S.cost(KINDS[here.car.model].price), fitOut)
    page:help("A bed, a stove and a box for 15 things. It belongs to this van and stays with it.")
  else
    page:action("Provisions for three meals, $" .. S.cost(24), provisions)
  end
  page:section("My camper vans")
  local ids = {}
  for id in pairs(vans) do ids[#ids + 1] = id end
  table.sort(ids)
  for _, id in ipairs(ids) do
    page:status(vans[id].name, function()
      local v, c = vans[id], cars and cars[id]
      if not v then return "-" end
      return (c and (c.state == "you" and "you sit in it" or c.state == "parked" and tostring(c.area or "parked") or c.state == "stolen" and "stolen" or c.state == "wreck" and "a wreck") or "not to be seen now") .. ", " .. stock(v) .. " things in it, " .. v.nights .. " nights"
    end)
  end
  if #ids == 0 then page:info("None yet. Buy a '78 Journey, '83 Moocher, '95 Trotter or a van in the app Forecourt (Market apps), park it and come back to this page.") end
  cfg = page:settings({
    {id = "visit", label = "Wild camping: the police look in", section = "Settings", min = 0, max = 60, step = 5, default = 20, unit = "%", help = "In the morning, away from camp sites and from your home. Twice as likely where many people are, half as much again in a park, and more where you were sent away. 0: nobody ever."},
  })
  page:section("Keys")
  page:key("camper", "What to do at the van", nil, function() menu() end)
  page:info("In testing, tested outside the game only. The van stays where you left it: this part never moves it, calls it or marks it on the map.")
end
function rebuild() wanted = true end              -- once a second at most, and never under the feet of a row that was pressed
build()

vh.every(1000, function()
  local now = vh.ticks()
  look(now)
  for id, since in pairs(missing) do if now - since > 10000 and cars then lost(id, ({stolen = true, wreck = true, auction = true})[(vans[id] or {}).state] == true, "not on the list any more") break end end
  if #back > 0 and now % 5000 < 1000 and not mission() and S.me() and S.alive(S.me()) then give(now) end
  if night and now - night.at > 60000 then night = nil end      -- Home and sleep said no
  if visit and mission() then S.leave(visit, "a mission began") end
  if wanted or S.cost(1000) ~= priced then build() end
end)
vh.after(3000, function() vh.emit("my_cars_ask", {}) end)
local function anew() close() load_() cars, missing, site, night, paid = nil, {}, nil, nil, {} vh.after(3000, function() vh.emit("my_cars_ask", {}) end) rebuild() end
vh.on("save_loaded", anew)
vh.on("player_spawned", function() here, visit, panel, night, busy = nil, nil, nil, nil, false end)
vh.on_stop(function()
  if busy then
    vh.dim(0, 300)
    local me = S.me()
    if me and not S.car(me) then S.still(me) end
  end
  close()
end)
