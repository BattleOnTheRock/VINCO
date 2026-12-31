-- Backroom: a made-up black market on the phone. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. Untested in the game.
--   offers         four to six of a pool, new every day of the game's clock and the same all day: a seller, how far they can be
--                  trusted, a price. Paid from the wallet, at once
--   the parcel     lies beside a road 250 to 900 m away (vh.road_near, at a real place when Map markers runs). A marker, a clock,
--                  a prompt. The trust of the seller decides whether anything is in it; too much heat, and the police sent it
--   services       points off the licence, a word at headquarters: no parcel, they take a minute
--   their order    one car a day, of a kind, without papers in your name (Economy says so), to a place, paid by its state
--   standing       grows with good deals: prices, trust, number of offers, and from 75 on a special offer
--   heat           grows with what you buy, falls by 15 a day
--   the sellers    more.lua: a field, a manner and a history with you, haggling, credit, meeting in person, wishes for the car,
--                  the street's share, a fence (off by default)
-- What a job cost comes back when it is not your fault: you die, a mission begins, the part is switched off, the game gives nothing.
-- Too late or called off by yourself: the money is gone. Money the game does not take at once (a full wallet, another booking) is
-- kept in "owed" and tried again.
--   loot           "loot" {id, what, value, from} of a big job or the dog: kept for you and answered with "loot_taken" {id} at once, or
--                  not wanted and not answered: then the sender pays you. The same id counts once. Sold here at once or to a buyer
-- Events: "forged" {what}, "points_gone" {points} to Economy, "police_called" to Police Supremacy (no witness is needed for this star),
-- "place_find" / "guide_to" to Map markers, "income" and "expense" for what comes and goes, "offence" and "deed" after a trap, "date_add"
-- for a debt, "known_add" for a seller you met. Heard: "area_name". Offers that need another part are not there without it.
-- Headings: vh.road_near gives degrees, everything else in the game is in radians.

local ID = "backroom"
local GAUZE, PAINKILLERS = 0xA059B91C, 0x3ADCAB33      -- as in Home and sleep
local PISTOL, REVOLVER, SHOTGUN, SMG, RIFLE = 0x5875B5DC, 0x63900E61, 0x2E40179C, 0x241C85A2, 0x298D4E30   -- keys of ARSENAL > Give weapon
local NEAR, FAR = 250, 900                             -- metres to a parcel
local COOL, SPECIAL_FROM, KEEP, SERVICE = 15, 75, 12, 45   -- heat a day; standing; messages; seconds a service takes
local CAR_OFF = 5                                      -- metres from the point of the road to a car that waits
local SELLERS = {{"Grey Heron", 72}, {"Mother Tide", 84}, {"Nine Lanterns", 58}, {"Quiet Otto", 90}, {"Paper Moth", 66}, {"The Ferryman", 78}, {"Salt & Sons", 49}, {"Blue Kettle", 62}}
local FAST = {"banshee", "comet7", "coquette", "elegy", "sultan"}      -- names of the spawn list, as in Street race
local WANTED = {                                       -- what they look for: the classes of the names list
  {name = "A pickup", base = 900, models = {"bison", "bison4", "bison900", "bison3800", "bobcatxl", "caracara4x4", "contender", "kamacho", "picador", "rancher", "rebel", "reclaimer", "riata", "sandking_4dr", "sandkingxt", "walton", "yosemite1500", "montagnepu"}},
  {name = "An SUV", base = 1100, models = {"aleutian", "allander", "astron", "baller2", "baller8", "cavalcade3", "dorado", "granger", "granger3600lx", "gresleyxt", "hellion", "jubilee", "landstalker2", "mesa", "montagnexl", "reblagts", "toros", "xls"}},
  {name = "A muscle car", base = 1500, models = {"buccaneer", "chino", "deviant", "dominator", "dominator9", "gauntlet4", "gauntlet5", "hustler", "impaler6", "phoenix", "ruiner", "slamvan", "yosemite", "montagne"}},
  {name = "A sports car", base = 2000, models = {"banshee", "buffalo", "carbonizzare", "comet7", "coquette", "coquette4", "elegy", "futo", "growler", "neon", "paragon", "schafter3", "sultan"}},
  {name = "A supercar", base = 3200, models = {"emerus", "furia", "italirsx", "tempesta", "thrax", "vitello", "zorrusso"}},
}
local cfg
local BY_NAME                                          -- what a thing is called: set below, with the list
local minute = function() return nil end               -- the minute of the game, for every booking (stage.lua, further down)
local custody = false                                  -- locked up: nothing starts, and what runs is called off
local compile = load                                   -- "load" is somebody else further down
local M                                                -- more.lua; without it the sellers are names with a percentage
local stand                                            -- stand.lua: a car parallel to the lane, beside it and not on it
local free                                             -- free.lua: is there room for it, or does another car stand there
local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function carOf(p) local v = n("PED::GET_VEHICLE_PED_IS_USING", p, false); return v and v ~= 0 and v or nil end
local function wanted() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) or 0 end
local function mission() return vh.has("mission") and vh.mission() == true end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function whole(v) return math.floor(tonumber(v) or 0) end
local function log(text) vh.log("backroom: " .. text) end
local function say(text) vh.notify("Backroom: " .. text) end
local function money(v)
  local s = tostring(math.floor(v)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
  return "$" .. s
end
local function distText(d)
  if vh.has("units") and vh.units() == "imperial" then return d < 320 and string.format("%d yd", math.floor(d * 1.0936)) or string.format("%.1f mi", d / 1609.344) end
  return d < 1000 and string.format("%d m", math.floor(d)) or string.format("%.1f km", d / 1000)
end
local function leftText(ms) local s = math.max(0, math.ceil(ms / 1000)); return string.format("%d:%02d", s // 60, s % 60) end

-- ---------------------------------------------------------------------------------------------------- who you are to them
local who, my                                          -- each character has a name of their own there
local job                                              -- the one thing that runs: a parcel, a service, their order
local function save() if who then vh.store.set("who_" .. who, my) end end
local function unread() local c = 0; for _, m in ipairs(my and my.msgs or {}) do if not m.read then c = c + 1 end end return c end
local function sign() if vh.has("phone_badge") then vh.phone_badge("market", unread()) end end
local function tell(from, text)                        -- a message of a seller: on the page, and a short note
  table.insert(my.msgs, 1, {from = from, text = text, at = string.format("%02d:%02d", n("CLOCK::GET_CLOCK_HOURS") or 0, n("CLOCK::GET_CLOCK_MINUTES") or 0)})
  while #my.msgs > KEEP do table.remove(my.msgs) end
  save()
  sign()
  if cfg.tell then vh.note{kind = "info", title = from, text = text} end
end
local nextPay = 0
local function settle(now)                             -- what you still get, as soon as the game takes it
  if not my or my.owed < 1 or now < nextPay then return end
  nextPay = now + 8000
  local part = math.min(5000, my.owed)
  local ok, why = vh.cash_add(part)
  log("pay " .. part .. ": " .. (ok and "booked" or "not now, " .. tostring(why)))
  if not ok then return end
  my.owed = my.owed - part
  local back = math.min(part, my.back or 0)            -- money of yours that waited (another character, a load) is told as money back when it is there
  if back > 0 then my.back = my.back - back; vh.emit("untaxed", {from = ID, amount = back, what = "money back", t = minute()}) end
  local late = math.min(part - back, my.untold or 0)   -- of a large sum each part is told when it is there: Economy waits a minute for it
  if late > 0 then my.untold = my.untold - late; vh.emit("income", {from = ID, what = "a buyer pays", sum = late, kind = "dirty", t = minute()}) end
  save()
end
local function pay(amount) my.owed = my.owed + math.floor(amount); save(); settle(vh.ticks()) end
vh.on("ledger_new", function(_, v)                     -- the game took what we paid you and did not book it after all: it is owed again
  if type(v) ~= "table" or v.mod ~= ID or v.why ~= "did not go through" or not my or whole(v.sum) >= 0 then return end
  my.owed = my.owed - whole(v.sum)
  log("a payment did not go through, " .. -whole(v.sum) .. " is owed again")
  save()
end)
local function earn(amount, what)                      -- not a refund: money that came from here
  if amount > 5000 then my.untold = (my.untold or 0) + math.floor(amount)
  else vh.emit("income", {from = ID, what = what, sum = math.floor(amount), kind = "dirty", t = minute()}) end
  pay(amount)
end
local function grow(by) my.standing = clamp(my.standing + by, 0, 100) end
local wage = function(sum) return sum end              -- what they pay you goes by Economy's money balance (stage.lua, further down)
-- A new day of theirs wants 40 minutes of play since the last one: a week in bed is not seven cars and seven rounds of offers.
local LIVED = 2400
local lived = tonumber(vh.store.get("lived", LIVED)) or LIVED
local livedKept = lived                                -- what the store has: written once a minute and when the part stops, not every 20 s
if vh.every then vh.every(20000, function()
  if lived >= LIVED or vh.paused() then return end
  lived = lived + 20
  if math.abs(lived - livedKept) >= 60 or lived >= LIVED then livedKept = lived; vh.store.set("lived", lived) end
end)
else LIVED = 0 end                                     -- nothing to count play with (a stand-in without it): then the calendar alone

-- ---------------------------------------------------------------------------------------------------- what the other parts say
local receipts                                         -- receipts.lua: an older save gives the money back. Only a forged paper is kept outside it
local papers, papersAt, policeAt = nil, -99999, -99999
vh.on("economy", function(_, v) if type(v) == "table" and type(v.papers) == "table" then papers, papersAt = v.papers, vh.ticks() end end)
vh.on("police_supremacy", function() policeAt = vh.ticks() end)
local street = 0                                       -- the heaviest conviction in your register, 0 to 3: who has one is no police here
vh.on("register", function(_, v) if type(v) == "table" then street = clamp(whole(v.worst), 0, 3) end end)
local function hasEconomy() return vh.ticks() - papersAt < 10000 end
local function hasPolice() return vh.ticks() - policeAt < 12000 end
local spots, spotsAt, nextFind = {}, -99999, 0         -- real places from Map markers
vh.on("place_found", function(_, v) if type(v) == "table" and v["for"] == ID and type(v.list) == "table" then spots, spotsAt = v.list, vh.ticks() end end)
local function findPlaces()                            -- asked only while somebody looks at the page
  if vh.ticks() < nextFind then return end
  nextFind = vh.ticks() + 15000
  vh.emit("place_find", {["for"] = ID, kinds = {"shop", "food", "service", "hotel"}, from = NEAR, to = FAR})
end

-- ---------------------------------------------------------------------------------------------------- the goods
-- give: hands it over, true or false and why. needs: only while that part runs. why: what speaks against it now.
local function guns(...)
  local list = {...}
  return function(j)
    if not vh.has("give_weapon") then return false, "this needs a newer menu" end
    -- Nobody here asks for a permit, so no answer is waited for. But whoever keeps the list of your guns hears where it came from.
    for _, key in ipairs(list) do vh.emit("gun_buy", {key = key, name = j and BY_NAME(j.id) or "a gun", class = j and j.id or "gun", price = j and j.price or 0, from = ID}) end
    local got = 0
    for _, key in ipairs(list) do if vh.give_weapon(me(), key) then got = got + 1; vh.emit("gun_got", {key = key, from = ID, hot = math.random(3) == 1}) end end
    return got > 0, "the game did not take the gun"
  end
end
local POOL = {
  {id = "pistol", pic = PISTOL, name = "A pistol without papers", base = 450, heat = 12, about = "Clean, no number on it. It is in a lunch box.", give = guns(PISTOL)},
  {id = "revolver", pic = REVOLVER, name = "An old revolver", base = 550, heat = 12, about = "Somebody's grandfather had it. Nobody asks for it any more.", give = guns(REVOLVER)},
  {id = "shotgun", pic = SHOTGUN, name = "A shotgun", base = 900, heat = 16, about = "In a guitar case. The case is not included.", give = guns(SHOTGUN)},
  {id = "smg", pic = SMG, name = "A submachine gun", base = 1300, heat = 20, about = "Small, loud, and it never belonged to you.", give = guns(SMG)},
  {id = "rifle", pic = RIFLE, name = "A rifle", base = 2200, heat = 24, about = "Fell off a lorry, they say. The lorry says nothing.", give = guns(RIFLE)},
  {id = "vest", pic = "good_vest", name = "Body armour", base = 600, heat = 6, about = "A vest, worn once. Put on as soon as you have the bag.", needs = "row",
   give = function() return vh.row("Vitals", "Fill body armour now") end},      -- the menu's row, confirmed in the game on 2026-12-17
  {id = "aid", pic = 0xD2801C3F, name = "A first-aid bag", base = 140, heat = 2, about = "Three Gauze and two Painkillers, no questions, no waiting room.", needs = "item",
   give = function()
     local ok, why = vh.give_item(GAUZE, 3)
     if ok then vh.after(2500, function() vh.give_item(PAINKILLERS, 2) end) end      -- the game books one after the other
     return ok, why
   end},
  {id = "licence", name = "A driving licence", base = 850, heat = 10, about = "Looks like the real one. One officer in four sees that it is not: a fine, and it is gone.", needs = "economy",
   why = function() return papers.licence and "You don't need one now" or nil end, give = function() return vh.emit("forged", {what = "car"}) end},
  {id = "permit", name = "A gun permit", base = 700, heat = 10, about = "With a stamp and a signature. Whose, nobody knows. One officer in four sees it.", needs = "both",
   why = function() return papers.gun and "You don't need one now" or nil end, give = function() return vh.emit("forged", {what = "gun"}) end},
  {id = "points", name = "Points gone", base = 800, heat = 8, service = true, about = "Somebody in the office makes a mistake: six points less on your licence.", needs = "economy",
   why = function() return (tonumber(papers.points) or 0) < 1 and "No points on your licence" or nil end, give = function() return vh.emit("points_gone", {points = 6}) end},
  {id = "word", name = "A word at headquarters", base = 900, heat = 10, service = true, police = true, about = "One call, and they look for somebody else. Up to three stars, in less than a minute.",
   why = function() local w = wanted(); return w < 1 and "Nobody is looking for you" or w > 3 and "Too hot, nobody helps you now" or nil end,
   give = function() if wanted() > 3 then return false, "it got too hot" end n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me()); return true end},
  {id = "car", name = "A fast car", base = 4800, heat = 22, car = true, about = "The keys are in it. It is reported stolen, so mind the police. Needs SETTINGS > Labs > experimental spawning."},
  {id = "tip", name = "A tip: hidden cash", base = 160, heat = 3, about = "Somebody hid an envelope and can't come back for it. Unless they did.",
   give = function() local sum = math.random(15, 60) * 10; earn(sum, "hidden cash"); return true, money(sum) .. " in an envelope" end},
}
local SPECIAL = {id = "special", name = "For friends: a crate", base = 2600, heat = 20, about = "Not for everybody: a revolver, a shotgun and a rifle in one crate, for the price of one and a half.", give = guns(REVOLVER, SHOTGUN, RIFLE)}
local BY = {special = SPECIAL}
BY_NAME = function(id) return BY[id] and BY[id].name or "a gun" end
for _, g in ipairs(POOL) do BY[g.id] = g end
for id, text in pairs({pistol = "the pistol", revolver = "the revolver", shotgun = "the shotgun", smg = "the submachine gun", rifle = "the rifle", vest = "the vest", aid = "the bag", licence = "the licence", permit = "the permit", tip = "the envelope", special = "the crate"}) do BY[id].short = text end
local function there_is(g)                             -- can it be had at all just now
  local need = g.needs
  return not need or need == "row" and vh.has("row") or need == "item" and vh.has("give_item") or need == "economy" and hasEconomy() or need == "both" and hasEconomy() and hasPolice()
end

-- ---------------------------------------------------------------------------------------------------- a new day
local function dice(seed)                              -- the day's own dice: math.random belongs to all parts together
  local x = (seed * 2654435761 + 12345) & 0x7FFFFFFF
  local function roll(a, b) x = (x * 1103515245 + 12345) & 0x7FFFFFFF; return a + (x >> 8) % (b - a + 1) end
  roll(1, 2); roll(1, 2)
  return roll
end
local function plate(o)                                -- how the order is called: one model by the name in the menu, or a class
  local name = o.model and vh.model_name(vh.find_model(o.model) or 0)
  return name and tostring(name):gsub(" %b()$", ""):sub(1, 22) or WANTED[o.kind].name
end
local function price(g, seller, roll)
  local trust = clamp(SELLERS[seller][2] + roll(-14, 14) + my.standing // 10 + 4 * street, 30, 97)
  local cost = g.base * (0.65 + trust * 0.005) * roll(90, 110) / 100 * (1 - my.standing * 0.0025)
  return trust, math.max(20, math.floor(cost / 10 + 0.5) * 10)
end
local function rollDay()                               -- all of the pool in the day's order; the page shows the first of those that can be had
  local roll, order = dice(my.salt + my.days), {}
  for i = 1, #POOL do order[i] = i end
  for i = #order, 2, -1 do local j = roll(1, i); order[i], order[j] = order[j], order[i] end
  my.offers, my.sold, my.count = {}, {}, 4 + (my.standing >= 35 and 1 or 0) + (my.standing >= 70 and 1 or 0)
  for _, i in ipairs(order) do
    local seller = roll(1, #SELLERS)
    local trust, cost = price(POOL[i], seller, roll)
    my.offers[#my.offers + 1] = {id = POOL[i].id, seller = seller, trust = trust, price = cost}
  end
  local second = M and dice(my.salt + my.days + 77777)      -- dice of its own: the first ones fall as they always did
  if M then for _, o in ipairs(my.offers) do M.offer(o, second) end end
  if my.standing >= SPECIAL_FROM then
    local _, cost = price(SPECIAL, 4, roll)
    my.offers[#my.offers + 1] = {id = "special", seller = 4, trust = 97, price = cost}
  end
  local kind = roll(1, #WANTED)
  if WANTED[my.next] then kind = my.next end           -- somebody told you yesterday
  my.next = nil
  local models = WANTED[kind].models
  my.order = {kind = kind, model = roll(1, 100) <= 35 and models[roll(1, #models)] or nil, seller = roll(1, #SELLERS)}
  my.order.pay = math.floor(WANTED[kind].base * roll(85, 115) / 100 * (my.order.model and 1.3 or 1) * (1 + my.standing * 0.003) / 10) * 10
  if M then M.wish(my.order, second) end
  log(string.format("day %d: %d offers, standing %d, heat %d, they look for %s", my.days, my.count, my.standing, my.heat, my.order.model or WANTED[kind].name))
end
local function today() return n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 0 end
local function newDay(day)
  my.day, my.days, my.heat = day, my.days + 1, math.max(0, my.heat - COOL)
  lived, livedKept = 0, 0
  vh.store.set("lived", 0)
  rollDay()
  save()
end
local function load(ped)
  local key = string.format("%X", vh.model_key(ped) or 0)
  if key == who then return end
  save()
  who = key
  local s = vh.store.get("who_" .. key, nil)
  s = type(s) == "table" and s or {}
  my = {standing = clamp(whole(s.standing), 0, 100), heat = clamp(whole(s.heat), 0, 100), day = tonumber(s.day), days = whole(s.days), salt = tonumber(s.salt) and whole(s.salt) or math.random(1, 9999) * 1000,
        owed = math.max(0, whole(s.owed)), deals = whole(s.deals), cheated = whole(s.cheated), cars = whole(s.cars), sold = {}, offers = {}, msgs = {}, count = clamp(whole(s.count), 4, 6), people = {}, tollDay = tonumber(s.tollDay), fenceDay = tonumber(s.fenceDay), fenced = whole(s.fenced), next = WANTED[s.next] and s.next or nil, untold = math.max(0, whole(s.untold)), back = math.max(0, whole(s.back)), loot = {}, lootIds = {}}
  for i = 1, #SELLERS do
    local h = type(s.people) == "table" and s.people["s" .. i]
    if type(h) == "table" then my.people["s" .. i] = {deals = math.max(0, whole(h.deals)), bad = math.max(0, whole(h.bad)), late = math.max(0, whole(h.late)), last = tonumber(h.last), look = type(h.look) == "string" and h.look or nil,
      warm = clamp(whole(h.warm), -8, 8), met = math.max(0, whole(h.met)), named = h.named == true or nil, mem = type(h.mem) == "string" and h.mem or nil, memDay = tonumber(h.memDay), sorry = tonumber(h.sorry)} end
  end
  for _, t in ipairs(type(s.loot) == "table" and s.loot or {}) do
    if type(t) == "table" and SELLERS[t.seller] and whole(t.value) > 0 then my.loot[#my.loot + 1] = {id = tostring(t.id), what = tostring(t.what), value = whole(t.value), seller = t.seller} end
  end
  for _, id in ipairs(type(s.lootIds) == "table" and s.lootIds or {}) do my.lootIds[#my.lootIds + 1] = tostring(id) end
  local c = s.credit
  if type(c) == "table" and SELLERS[c.seller] and whole(c.sum) > 0 and tonumber(c.due) then my.credit = {sum = whole(c.sum), seller = c.seller, id = c.id, due = whole(c.due), late = clamp(whole(c.late), 0, 2), warned = c.warned == true, asked = c.asked == true} end
  for k in pairs(type(s.sold) == "table" and s.sold or {}) do my.sold[tostring(k)] = true end
  for _, o in ipairs(type(s.offers) == "table" and s.offers or {}) do
    if type(o) == "table" and BY[o.id] and SELLERS[o.seller] and whole(o.price) > 0 then my.offers[#my.offers + 1] = {id = o.id, seller = o.seller, trust = clamp(whole(o.trust), 0, 100), price = clamp(whole(o.price), 1, 20000), hag = tonumber(o.hag), said = type(o.said) == "string" and o.said or nil} end
  end
  local o = s.order
  if type(o) == "table" and WANTED[o.kind] and SELLERS[o.seller] and whole(o.pay) > 0 then
    my.order = {kind = o.kind, model = type(o.model) == "string" and o.model or nil, seller = o.seller, pay = whole(o.pay), done = o.done == true, wish = type(o.wish) == "string" and o.wish or nil}
  end
  for _, m in ipairs(type(s.msgs) == "table" and s.msgs or {}) do
    if type(m) == "table" and #my.msgs < KEEP then my.msgs[#my.msgs + 1] = {from = tostring(m.from), text = tostring(m.text), at = tostring(m.at or ""), read = m.read == true} end
  end
  local u = s.under
  if type(u) == "table" and BY[u.id] then              -- this save was made while it was under way, or the game broke off: it never came
    my.sold[u.id] = nil
    if u.credit then if my.credit and my.credit.id == u.id then my.credit = nil end
    else local sum = clamp(whole(u.price), 0, 20000); my.owed, my.back = my.owed + sum, my.back + sum end
    log(tostring(u.id) .. ": was under way when this was saved, " .. (u.credit and "nothing is owed for it" or "the money comes back"))
    save()
  end
  if #my.offers == 0 or not my.order then my.day = today(); rollDay(); save() end
  sign()
end

-- ---------------------------------------------------------------------------------------------------- one job at a time
local function endJob()                                -- on every way out: nothing of it stays in the world
  local j = job
  if not j then return end
  job = nil
  if my.under then my.under = nil; save() end
  if M then M.jobOver(j) end
  if j.mark then vh.marker_remove(j.mark) end
  if j.prompt then vh.note_close(j.prompt) end
  if j.thing then vh.release(j.thing) end
  if j.kind ~= "service" then vh.task_line("job"); vh.emit("guide_off", {from = ID}) end
end
local function callOff(text, waits)                    -- not your fault: what you paid comes back. waits: not now, you are in another body
  local j = job
  if not j then return end
  endJob()
  log(j.id .. ": called off, " .. text)
  if j.price and waits then my.sold[j.id] = nil; my.owed, my.back = my.owed + j.price, (my.back or 0) + j.price      -- each of the two has a wallet of their own
  elseif j.price then my.sold[j.id] = nil; pay(j.price); vh.emit("untaxed", {from = ID, amount = j.price, what = "money back: " .. BY[j.id].name, t = minute()}) end
  if j.credit then my.sold[j.id] = nil; M.over(j, "off"); text = text .. " · you owe nothing for it" end
  save()
  say(text .. (j.price and " · your " .. money(j.price) .. (waits and " wait for the one who paid" or " come back") or ""))
end
local function police(stars)                           -- the game gives the stars; Police Supremacy is told first that no witness is needed
  vh.emit("police_called", {})
  vh.after(1000, function()
    local p = me()
    if p and wanted() < stars and not n("ENTITY::IS_ENTITY_DEAD", p) then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, stars) end
    log("trap: " .. stars .. " star(s) asked for, " .. wanted() .. " now")
  end)
end
local function outcome()                               -- the parcel is open, or the minute is over
  local j = job
  local g, seller = BY[j.id], SELLERS[j.seller][1]
  if j.trap then
    endJob()
    local stars = my.heat > 60 and 2 or 1
    my.heat = my.heat // 2
    if M then M.over(j, "trap") end
    save()
    vh.note{kind = "alarm", title = "Backroom", text = "It was a trap: the police sent this one"}
    return police(stars)
  end
  if j.cheat then
    endJob()
    if j.taken then return save() end                  -- the street has it: the seller did nothing wrong
    my.cheated = my.cheated + 1
    if M then M.over(j, "cheat") end
    log(j.id .. ": cheated, trust was " .. j.trust)
    say(g.service and "nothing happened, and nobody answers any more" or g.car and "there is no car here, only an empty place" or "the parcel is empty")
    return save()
  end
  local ok, why = true, nil
  if not g.car then ok, why = g.give(j)
  elseif there(j.thing) then                           -- yours from here on, where it stands. Without papers: nobody asks to have it registered
    local at = pos(j.thing)
    vh.emit("car_bought", {from = ID, model = tostring(vh.model_name(vh.model_key(j.thing) or 0) or ""), name = g.name, sum = j.price or 0, trade = true, stolen = true, t = minute(),
      at = {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", j.thing) or 0}})
  end
  if not ok then return callOff("nothing came of it: " .. tostring(why)) end
  endJob()
  grow(4)
  my.deals = my.deals + 1
  if M then M.over(j, "good") end
  local paper = ({licence = "car", permit = "gun"})[j.id]
  if receipts and paper and j.price then receipts.bought("paper", j.price, g.name, {what = paper}) end
  log(j.id .. ": handed over")
  vh.note{kind = "receipt", title = "Backroom", text = g.name .. (type(why) == "string" and why ~= "" and g.id == "tip" and ": " .. why or "")}
  tell(seller, ({"Good to deal with you.", "All right? Then we never spoke.", "Tell nobody. Come back."})[math.random(3)])
end

-- A place beside the road: at a real place when Map markers has some, else any road in that distance.
local function spot(off)
  if not vh.has("road_near") then return nil end
  local here = pos(me())
  local function beside(road, h)                       -- to the right of the lane; the road's heading is in degrees
    local a = math.rad(h or 0)
    return {x = road.x + math.cos(a) * off, y = road.y + math.sin(a) * off, z = road.z}, a
  end
  if vh.ticks() - spotsAt < 60000 and #spots > 0 then
    local at = math.random(#spots)
    for i = 0, math.min(#spots, 6) - 1 do
      local s = spots[(at + i - 1) % #spots + 1]
      if type(s) == "table" and tonumber(s.x) and tonumber(s.y) then
        local road, h = vh.road_near({x = s.x, y = s.y, z = here.z}, 70)
        if road and flat(road, s) < 70 and flat(road, here) >= NEAR and flat(road, here) <= FAR then
          local p, a = beside(road, h)
          return p, a, tostring(s.name):sub(1, 40)
        end
      end
    end
  end
  for i = 1, 24 do                                -- a road is known only up to about 420 m away: the second half looks there
    local a, far = math.random() * 2 * math.pi, 300 + math.random() * (i <= 12 and 550 or 100)
    local road, h = vh.road_near({x = here.x + math.cos(a) * far, y = here.y + math.sin(a) * far, z = here.z})
    if road and flat(road, here) >= NEAR and flat(road, here) <= FAR then return beside(road, h) end
  end
end
local function markIt(j, name, colour)
  j.mark = vh.marker_add(j.at, "objective")
  if j.mark and vh.has("marker_colour") then vh.marker_colour(j.mark, colour) end
  if j.mark and vh.has("marker_name") then vh.marker_name(j.mark, name) end
  vh.emit("guide_to", {name = name, x = j.at.x, y = j.at.y, z = j.at.z, from = ID})
end
local function moveTo(j, at, heading)                  -- the car stands a little further along: marker and way go with it
  local far = flat(at, j.at) > 3
  j.at, j.heading = {x = at.x, y = at.y, z = at.z}, heading
  if not far then return end
  if j.mark and vh.has("marker_move") then vh.marker_move(j.mark, j.at) end
  vh.emit("guide_to", {name = "The car", x = at.x, y = at.y, z = at.z, from = ID})
end
local function notNow(alsoWanted)                      -- why nothing can be started now, or nil
  local p = me()
  if not my or not p then return "One moment" end
  if job then return "One thing at a time" end
  if n("ENTITY::IS_ENTITY_DEAD", p) then return "Not now" end
  if custody then return "Not while you are locked up" end
  if mission() then return "Not during a mission" end
  local body = vh.model_name(vh.model_key(p) or 0)     -- the two of the story are player_... in the names list
  if type(body) == "string" and not body:lower():find("player") and not body:lower():find("lucia") and not body:lower():find("jason") then return "Not in somebody else's body" end
  if not alsoWanted and wanted() > 0 then return "Not while the police are after you" end
end
local function blocked(o, how)
  local g = BY[o.id]
  if my.sold[o.id] then return "Gone, come back tomorrow" end
  if not there_is(g) then return "Not to be had now" end
  local why = notNow(g.police) or g.why and g.why() or M and M.refuses(o)
  if why then return why end
  if how == "credit" then return end
  return (vh.cash() or 0) < (how == "meet" and M.meetPrice(o) or o.price) and "Not enough cash in your wallet" or nil
end
local function trapChance() return cfg.traps and math.min(40, 2 + my.heat * 0.35) or 0 end
local function buy(o, how)                             -- how: "credit", "meet" (more.lua) or nothing: paid now, and it lies somewhere
  if not my then return end
  local why = blocked(o, how) or how == "credit" and M.creditWhy(o) or how == "meet" and M.meetWhy(o)
  if why then return say(why) end
  local g, seller = BY[o.id], SELLERS[o.seller][1]
  local at, heading, place
  if not g.service then
    at, heading, place = spot(how == "meet" and 8 or g.car and CAR_OFF or 6)
    if not at then return say("no quiet place around here, try it somewhere else") end
  end
  local now = vh.ticks()
  if how == "meet" then                                -- nothing is paid yet
    local far = flat(at, pos(me()))
    job = {kind = "meet", id = o.id, seller = o.seller, trust = 100, offer = o, cost = M.meetPrice(o), at = at, heading = (heading or 0) + math.pi / 2, place = place, trap = math.random() * 100 < trapChance(), far = far, total = math.floor((180 + far * 0.4) * 10 * cfg.time)}
    job.till = now + job.total
    log(string.format("meeting for %s, heat %d, at %.1f %.1f %.1f, %d m", o.id, my.heat, at.x, at.y, at.z, math.floor(far)))
    markIt(job, SELLERS[o.seller][1], "purple")
    return tell(seller, "I wait at the marker for " .. leftText(job.total) .. ". Come alone, and bring " .. money(job.cost) .. ".")
  end
  if how ~= "credit" then
    local ok, no = vh.cash_take(o.price)
    if not ok then return say("not paid: " .. tostring(no)) end
    vh.emit("expense", {from = ID, what = g.name, sum = o.price, kind = "dark", t = minute()})
  else M.lend(o) end
  job = {kind = g.service and "service" or "drop", id = o.id, seller = o.seller, trust = o.trust, price = how ~= "credit" and o.price or nil, credit = how == "credit" or nil, at = at, heading = heading, place = place,
         cheat = how ~= "credit" and cfg.cheats and math.random(100) > o.trust, trap = not g.service and math.random() * 100 < trapChance()}
  my.sold[o.id] = true
  my.under = {id = o.id, price = job.price, credit = job.credit}      -- in the store until it is over: a crash or a load must not swallow what was paid
  my.heat = math.min(100, my.heat + g.heat)
  save()
  local far = at and flat(at, pos(me())) or 0
  job.total = math.floor(g.service and SERVICE * 1000 or (120 + far * 0.4) * 10 * cfg.time)
  job.till, job.far = now + job.total, at and far or nil
  log(string.format("%s for %d, trust %d, heat %d%s", o.id, o.price, o.trust, my.heat, at and string.format(", at %.1f %.1f %.1f, %d m", at.x, at.y, at.z, math.floor(far)) or ""))
  if g.service then return tell(seller, "Paid. Give it a minute, and don't call.") end
  markIt(job, g.car and "The car" or "The parcel", "purple")
  tell(seller, (g.car and "It stands" or "It lies") .. " by the road, at the marker. You have " .. leftText(job.total) .. "." .. (place and " · " .. place or ""))
end

-- What others brought in here (more.lua): a buyer waits by the road, as at a meeting. You carry it, so the police can sit there too.
local function handover(t, sum)
  local why = notNow()
  if why then return say(why) end
  local at, heading, place = spot(8)
  if not at then return say("no quiet place around here, try it somewhere else") end
  local far = flat(at, pos(me()))
  job = {kind = "loot", id = "loot", seller = t.seller, trust = 100, loot = t, cost = sum, at = at, heading = (heading or 0) + math.pi / 2, place = place, trap = math.random() * 100 < trapChance(), far = far, total = math.floor((180 + far * 0.4) * 10 * cfg.time)}
  job.till = vh.ticks() + job.total
  log(string.format("handover of %s for %d, heat %d, at %.1f %.1f %.1f, %d m", t.what, sum, my.heat, at.x, at.y, at.z, math.floor(far)))
  markIt(job, SELLERS[t.seller][1], "purple")
  tell(SELLERS[t.seller][1], "The buyer waits at the marker for " .. leftText(job.total) .. ". " .. money(sum) .. ", and no questions.")
end

-- ---------------------------------------------------------------------------------------------------- their order
local keys = {}                                        -- the models of an order as keys, looked up once
local function fits(o, car)
  local name = o.model or o.kind
  if not keys[name] then
    keys[name] = {}
    for _, m in ipairs(o.model and {o.model} or WANTED[o.kind].models) do local k = vh.find_model(m); if k then keys[name][k] = true end end
  end
  return keys[name][vh.model_key(car)] == true
end
local function acceptOrder()
  if not my then return end
  local o = my.order
  local why = o.done and "They have their car for today" or notNow() or M and M.wishWhy(o)
  if why then return say(why) end
  local at, _, place = spot(4)
  if not at then return say("no quiet place around here, try it somewhere else") end
  job = {kind = "order", id = "order", seller = o.seller, at = at, far = flat(at, pos(me())), place = place, o = o, total = math.floor(7200 * cfg.time * (o.wish == "fast" and 0.6 or 1))}
  job.till = vh.ticks() + job.total
  log(string.format("order %s for %d, at %.1f %.1f %.1f", o.model or WANTED[o.kind].name, o.pay, at.x, at.y, at.z))
  markIt(job, "The buyer", "orange")
  tell(SELLERS[o.seller][1], plate(o) .. ": no papers in your name. " .. (M and M.wishText(o) and M.wishText(o) .. " " or "") .. "Leave it at the marker. You have " .. leftText(job.total) .. ".")
end
local function part(v) v = tonumber(v) or 1; return clamp(v > 1.5 and v / 1000 or v, 0, 1) end      -- the game says 0 to 1, older notes 0 to 1000
local function stateOf(car) return part(n("VEHICLE::GET_VEHICLE_BODY_HEALTH", car)) * 0.6 + part(n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car)) * 0.4 end
local function sellCar(j)
  local car, o = j.car, j.o
  local state = stateOf(car)
  local sum = math.floor(wage(o.pay) * (0.3 + 0.7 * state) / 10 + 0.5) * 10
  -- theirs now: nobody drives it any more. It is a car of the street, so the game clears it away by itself once you are gone.
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true)
  n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", car, 2)
  local buyer = j.q                                    -- they stay for a word
  j.q = nil
  endJob()
  o.done = true
  grow(6)
  my.cars, my.heat = my.cars + 1, math.min(100, my.heat + 6)
  if M then M.over(j, "good") end
  log(string.format("order: sold, state %.2f, %d paid", state, sum))
  earn(sum, "a car for them")
  vh.note{kind = "receipt", title = "Backroom", text = string.format("The car is theirs · %d %% of it in one piece", math.floor(state * 100)), amount = "+ " .. money(sum)}
  local word = state > 0.85 and "Beautiful. You have an eye for it." or state > 0.5 and "A few scratches. It will do." or "What did you do to it? Never mind."
  if not (M and buyer and M.carSold(j, buyer, sum, word)) then tell(SELLERS[o.seller][1], word) end
end
local function hint(j, id, text) if j.said ~= id then j.said = id; say(text) end end      -- once, until something else is to say
local function tickOrder(j, p, now)
  if M then M.buyer(j, j.far or 1e9) end
  local car = carOf(p)
  if car then
    if car ~= j.inside then j.inside, j.since, j.checked = car, now, nil end
    if fits(j.o, car) then
      -- Economy's words are about the car you sit in: only what came a second after you got in counts
      if not j.checked and hasEconomy() and papersAt > j.since + 1000 then j.checked = papers.mine == true and "yours" or "clean" end
      if j.checked == "yours" then j.car = nil; return hint(j, "yours", "that one is registered to you, they don't touch it") end
      if j.car ~= car then j.car = car; hint(j, "fits", "that is what they are looking for. Bring it to the marker") end
      if flat(pos(car), j.at) < 14 and n("ENTITY::GET_ENTITY_SPEED", car) < 1 then hint(j, "out", "get out and leave the keys in it") end
    end
    return
  end
  j.inside = nil
  if not j.car then return end
  if not there(j.car) or n("ENTITY::IS_ENTITY_DEAD", j.car) then j.car = nil; return hint(j, "gone", "that car is gone. They still want one") end
  if flat(pos(j.car), j.at) > 14 or flat(pos(j.car), pos(p)) > 60 or not n("PED::IS_PED_ON_FOOT", p) then return end
  if hasEconomy() and not j.checked then return hint(j, "check", "sit in it a moment longer, they are looking at the papers") end
  if wanted() > 0 then return hint(j, "police", "not with the police behind you") end
  local no = M and M.wishNo(j.o, stateOf(j.car))
  if no then return hint(j, "wish", no) end
  if M and M.toll(j, function() if job == j and j.car then if j.cheat then endJob(); j.o.done = true; save(); say("the car is gone, and so are they") else sellCar(j) end end end) then return end
  if j.tolled and not j.o.done and j.car and M then return end      -- they are still talking to you
  sellCar(j)
end

-- ---------------------------------------------------------------------------------------------------- the parcel
local function bring(j, model, make)                   -- something into the world, once; the game needs a few frames for it
  if j.asked then return end
  j.asked = true
  vh.after(0, function()
    local key = vh.find_model(model)
    local e = key and make(key) or nil
    if job ~= j then if e then vh.release(e) end return end      -- over while the game made it
    j.thing, j.none = e, not e
    log(model .. (e and " is there" or " could not be made"))
  end)
end
local function room(j)                                 -- is there a free place for the car; else once more in three seconds
  if j.asked or not free then return true end
  local now, r = vh.ticks(), j.heading
  if now < (j.look or 0) then return false end
  local at, h, _, taken = free.near({x = j.at.x - math.cos(r) * CAR_OFF, y = j.at.y - math.sin(r) * CAR_OFF, z = j.at.z}, r, CAR_OFF, 40)
  j.full = not at
  if at then moveTo(j, at, h) return true end
  j.look = now + 3000
  if j.said ~= "full" then log(taken) end
  hint(j, "full", "every place there is taken. They bring the car as soon as there is room")
  return false
end
local function warned(j, d)                            -- somebody who likes you: that one is not theirs
  if not (M and M.warn(j, d)) then return end
  callOff("that one was from the police")
  my.sold[j.id] = true
  save()
  return true
end
local function tickCar(j, p, d)
  if warned(j, d) then return end
  if d < 90 and not j.cheat and room(j) then
    bring(j, FAST[(my.days + j.seller) % #FAST + 1], function(key)
      local e = vh.spawn_vehicle(key, {x = j.at.x, y = j.at.y, z = j.at.z + 0.5}, j.heading)
      if e then
        local h = j.heading
        if stand then stand(e, {x = j.at.x - math.cos(h) * CAR_OFF, y = j.at.y - math.sin(h) * CAR_OFF, z = j.at.z}, h, function(ok, crowded)
          if not ok or job ~= j or j.thing ~= e or carOf(me()) == e then return end
          if crowded then vh.delete(e); j.thing, j.asked, j.full, j.look = nil, nil, true, vh.ticks() + 3000      -- not on top of another one: once more
          else moveTo(j, pos(e), h) end
        end, free) else n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", e, true, 0, false) end
        n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", e, 1)
        n("VEHICLE::SET_VEHICLE_IS_STOLEN", e, true)
        log(string.format("car: heading asked %.2f, got %.2f, stolen %s", h, n("ENTITY::GET_ENTITY_HEADING", e) or -9, tostring(n("VEHICLE::IS_VEHICLE_STOLEN", e))))
      end
      return e
    end)
    if j.none then return callOff("the car could not be brought. Is SETTINGS > Labs > experimental spawning ON?") end
  end
  if j.cheat then if d < 15 then outcome() end return end
  if not j.thing then return end
  if not there(j.thing) then return callOff("the car is gone") end
  if carOf(p) == j.thing then outcome() end            -- you sit in it: vh.release leaves a car you sit in to you
end
local function tickParcel(j, p, d)
  if warned(j, d) then return end
  if d < 60 then
    bring(j, "prop_am_bag_briefcase_01a", function(key)
      local e = vh.spawn_object(key, {x = j.at.x, y = j.at.y, z = j.at.z + 0.3})
      if e then n("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", e, true) end
      return e
    end)
  end
  -- Without the case (spawning is off) the place alone is enough. The road's height is a little off beside it: four metres.
  local ready = d < 10 and (j.thing or j.none) and n("PED::IS_PED_ON_FOOT", p)
  if ready and wanted() > 0 then ready = false; hint(j, "police", "not with the police behind you") end
  if ready and not j.prompt then
    local at = there(j.thing) and pos(j.thing) or j.at
    log(string.format("parcel: %.1f m away, %.1f m lower than you", d, pos(p).z - at.z))
    j.prompt = vh.prompt{text = "Take the parcel", at = at, radius = 4, on_use = function()
      if job ~= j or wanted() > 0 or j.tolled then return end
      if not (M and M.toll(j, function() if job == j then outcome() end end)) then outcome() end
    end}
  elseif not ready and j.prompt then vh.note_close(j.prompt); j.prompt = nil end
end
local function tooLate()
  local j = job
  if j.full then return callOff("there was no room for the car") end      -- they never brought it
  endJob()
  log(j.id .. ": too late")
  if M then M.over(j, "late") end
  if j.kind == "order" then say("too late, they found their car elsewhere")
  elseif j.kind == "meet" or j.kind == "loot" then say("too late, nobody waits any more")
  else grow(-2); say("too late, somebody else has it now" .. (j.credit and ". You still owe the money" or "")) end
  save()
end
local function drop()                                  -- by yourself: the money stays with them
  local j = job
  if not j then return say("nothing is running") end
  if j.kind == "service" then return say("that can't be stopped any more") end
  endJob()
  if j.price then grow(-1) end
  save()
  say(j.price and "called off, they keep the money" or j.credit and "called off. You still owe the money" or "called off")
end

local nextTick, nextLine = 0, 0
local function line(now)
  local j = job
  if j.kind == "service" or now < nextLine then return end
  nextLine = now + 250
  local g, left = BY[j.id], j.till - now
  vh.task_line("job", {left = j.kind == "order" and "They want: " .. plate(j.o) or (j.kind == "meet" or j.kind == "loot") and SELLERS[j.seller][1] or g.car and "The car" or "The parcel", mid = leftText(left),
    right = j.kind == "order" and "up to " .. money(wage(j.o.pay)) or j.far and distText(j.far) or nil, progress = clamp(left / j.total, 0, 1), warn = left < 30000})
end
vh.on_frame(function()
  local now = vh.ticks()
  if job then line(now) end
  if now < nextTick then return end
  nextTick = now + (job and 500 or 2000)
  local p = me()
  if not p or not cfg or n("CAM::IS_SCREEN_FADED_OUT") or n("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") then return end
  if n("ENTITY::IS_ENTITY_DEAD", p) then return callOff("you are down") end
  if not job then
    load(p)
    local day = today()
    if my.day ~= day and lived >= LIVED then newDay(day) end
    if M then M.debt(custody or mission()) end
    return settle(now)
  end
  local j = job
  if mission() then return callOff("a mission begins") end
  if now >= j.till then if j.kind == "service" then return outcome() end return tooLate() end
  if j.kind == "service" then return end
  local d = flat(pos(p), j.at)
  j.far = d
  if j.kind == "meet" or j.kind == "loot" then return M.tickMeet(j, d) end
  if j.kind == "order" then tickOrder(j, p, now) elseif BY[j.id].car then tickCar(j, p, d) else tickParcel(j, p, d) end
end)
vh.on("player_died", function() callOff("you are down") end)
vh.on("custody", function(_, v)
  custody = type(v) == "table" and v.on == true
  if custody and job and job.kind ~= "service" then callOff("they have locked you up") end
end)
vh.on("player_spawned", function(_, v)                 -- after a death nothing runs any more; else another character, or a save was loaded
  if not job then return end
  local ped = me()
  local load = type(v) == "table" and v.why == "load"  -- the menu says it (since 2026-12-26). A save of the other character is a load as well, not a switch
  local other = not load and ped and string.format("%X", vh.model_key(ped) or 0) ~= who
  if other then return callOff("you are somebody else now", true) end      -- the money waits for the one who paid it
  log(job.id .. ": the game was loaded, its save says what you have")      -- paid back it could be there twice
  if job.credit then M.over(job, "off"); save() end    -- but nobody asks for the money of a parcel you never saw
  endJob()
end)
-- After a load the wallet and the store are those of that save, and it says itself what you have: nothing is paid back, said or written.
local function ended(why)
  if why == "load" or why == "undo" or why == "fresh" then return endJob() end
  callOff("switched off")
  if M and M.fenceDone then M.fenceDone(true) end      -- something was handed to the fence a moment ago: paid now, or it would be gone for nothing
  vh.store.set("lived", lived)
  save()
end
vh.on_stop(function(why) ended(why) end)

-- ---------------------------------------------------------------------------------------------------- the page on the phone
local function heatWord() return my.heat >= 60 and "they watch you" or my.heat >= 25 and "noticed" or "quiet" end
local function shown()                                 -- today's offers that can be had, the special one last
  local out = {}
  for _, o in ipairs(my.offers) do if o.id ~= "special" and #out < my.count and (there_is(BY[o.id]) or my.sold[o.id]) then out[#out + 1] = o end end
  for _, o in ipairs(my.offers) do if o.id == "special" then out[#out + 1] = o end end
  return out
end
local function jobName(j) return j.kind == "order" and plate(j.o) or j.kind == "loot" and M.lootName(j.loot) or BY[j.id].name end
local function offerOf(id) for _, o in ipairs(shown()) do if o.id == id then return o end end end
local text, common = nil, nil
if vh.read_file then text, common = vh.read_file("more.lua"), vh.read_file("stage.lua") end
if text and common then
  local S = compile(common, "=stage")()(vh, ID)
  wage, minute = S.wage, S.minute
  receipts = compile(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
    paper = {has = function(d) return papers == nil or papers[d.what == "car" and "forged" or "forged_gun"] == true end, undo = function(d) vh.emit("forged_found", {what = d.what}) end},
  })
  local park = vh.read_file("stand.lua")
  stand = park and compile(park, "=stand")()(vh, S, log) or nil
  local places = vh.has("nearby_vehicles") and vh.read_file("free.lua")
  free = places and compile(places, "=free")()(vh, S) or nil
  M = compile(text, "=more")()(vh, S, {SELLERS = SELLERS, BY = BY, my = function() return my end, job = function() return job end, cfg = function() return cfg or {} end,
    say = say, tell = tell, money = money, log = log, save = save, earn = earn, grow = grow, endJob = endJob, outcome = outcome, notNow = notNow, blocked = blocked, buy = buy, offer = offerOf, wanted = wanted, handover = handover,
    wanted_kinds = function() return #WANTED end, kindName = function(i) return WANTED[i] and WANTED[i].name or "a car" end, onFoot = function() return n("PED::IS_PED_ON_FOOT", me()) end})
end
local function view(path)
  local ped = me()
  if ped and not job then load(ped) end
  if not my then return {title = "Backroom", {kind = "text", text = "No connection."}} end
  findPlaces()
  local own = M and M.view(path)
  if own then return own end
  local id = path:match("^offer:(%w+)$")
  if id then
    for _, o in ipairs(shown()) do
      if o.id == id then
        local g = BY[id]
        local p = {title = SELLERS[o.seller][1],
          {kind = "head", text = g.name, right = money(o.price), sub = "Trust " .. o.trust .. " %"},
          {kind = "text", text = g.about},
          {kind = "text", tone = "quiet", text = g.service and "You pay now. It takes a minute, if it happens at all." or "You pay now. Then it lies beside a road 250 to 900 m away. Come too late and it is gone, and so is your money."},
          {kind = "button", text = "Pay " .. money(o.price), why = blocked(o), confirm = "Pay " .. money(o.price) .. " in cash? In " .. 100 - o.trust .. " of 100 cases you get nothing for it.", on = function() buy(o) end}}
        if M then M.offerPage(p, o) end
        return p
      end
    end
    return {title = "Backroom", {kind = "text", text = "This offer is gone."}}
  end
  if path == "order" then
    local o = my.order
    return {title = "They are looking for",
      {kind = "head", text = plate(o), right = money(wage(o.pay)), sub = SELLERS[o.seller][1] .. " · paid by its state"},
      {kind = "text", text = "Any one of that kind, as long as it has no papers in your name. Bring it, get out, leave it there. A wreck still brings a third." .. (M and M.wishText(o) and " " .. M.wishText(o) or "")},
      {kind = "button", text = "I bring one", why = o.done and "They have their car for today" or notNow() or M and M.wishWhy(o) or nil, on = acceptOrder}}
  end
  if path == "job" then
    local j = job
    if not j then return {title = "Backroom", {kind = "text", text = "Nothing is running."}} end
    local p = {title = "Running", {kind = "head", text = jobName(j), right = leftText(j.till - vh.ticks()), sub = SELLERS[j.seller][1]},
      {kind = "text", text = j.kind == "service" and "They are at it. You will see." or "By the road, at the marker" .. (j.place and " · " .. j.place or "") .. (j.far and " · " .. distText(j.far) .. " from you" or "")}}
    if j.kind ~= "service" then p[3] = {text = "Call it off", danger = true, confirm = j.price and "Call it off? Your " .. money(j.price) .. " stay with them." or j.credit and "Call it off? You still owe the money." or "Call it off?", on = drop} end
    return p
  end
  if path == "messages" then
    local p, new = {title = "Messages"}, false
    for _, m in ipairs(my.msgs) do
      p[#p + 1] = {kind = "section", text = m.from .. (m.at ~= "" and " · " .. m.at or "")}
      p[#p + 1] = {kind = "text", text = m.text}
      if not m.read then m.read, new = true, true end
    end
    if new then save(); sign() end
    if #p == 0 then p[1] = {kind = "text", text = "Nobody has written to you."} end
    return p
  end
  local p = {title = "Backroom", {kind = "head", text = "Cash only", right = money(vh.cash() or 0), sub = "No names, no questions, no refunds"}}
  local function add(i) p[#p + 1] = i end
  if job then add({text = jobName(job), sub = "Running", right = leftText(job.till - vh.ticks()), tone = "warn", open = "job"}) end
  if M then M.homePage(add) end
  if my.owed > 0 then add({text = "You still get", sub = "As soon as your wallet takes it", right = money(my.owed), tone = "good"}) end
  add({kind = "bar", text = "Heat", right = heatWord(), value = my.heat / 100, tone = my.heat >= 60 and "bad" or my.heat >= 25 and "warn" or "good"})
  add({kind = "bar", text = "Your name", right = my.standing .. " of 100", value = my.standing / 100})
  add({kind = "section", text = "Today"})
  for _, o in ipairs(shown()) do
    local sold = my.sold[o.id]
    add({text = BY[o.id].name, picture = BY[o.id].pic, sub = SELLERS[o.seller][1] .. " · trust " .. o.trust .. " %", right = sold and "gone" or money(o.price), tone = sold and "quiet" or o.id == "special" and "good" or nil, open = not sold and "offer:" .. o.id or nil})
  end
  add({kind = "section", text = "They are looking for"})
  add({text = plate(my.order), sub = SELLERS[my.order.seller][1] .. (my.order.done and "" or " · today only"), right = my.order.done and "done" or money(wage(my.order.pay)), tone = my.order.done and "quiet" or nil, open = not my.order.done and "order" or nil})
  add({text = "Messages", right = unread() > 0 and unread() .. " new" or tostring(#my.msgs), tone = unread() > 0 and "good" or "quiet", open = "messages"})
  if M then M.homeEnd(add) end
  return p
end
if vh.has("phone_app") then vh.phone_app{id = "market", name = "Backroom", icon = "bag", colour = 0x4A3B57, view = view} end

-- ---------------------------------------------------------------------------------------------------- the page in the menu
local page = vh.page("Backroom")
page:section("Now")
page:status("Running", function() return job and jobName(job) .. " · " .. leftText(job.till - vh.ticks()) or "nothing" end)
page:status("Heat", function() return my and my.heat .. " of 100 · " .. heatWord() or "-" end)
page:status("Your name with them", function() return my and my.standing .. " of 100" or "-" end)
page:status("Deals, cheated, cars brought", function() return my and my.deals .. ", " .. my.cheated .. ", " .. my.cars or "-" end)
page:status("You still get", function() return my and my.owed > 0 and money(my.owed) or "nothing" end)
if M then
  page:status("You owe them", function() local c = my and my.credit return c and money(c.sum) .. ", " .. SELLERS[c.seller][1] or "nothing" end)
  page:action("Pay your debt", M.repay)
  page:help("Buying on credit costs 15 % more. A day later you pay, or it becomes more, twice.")
end
page:info("Everything is on your phone: press the key for the apps, open Backroom.")
page:section("Without the phone")
local pick = 1
page:choice("Offer", {"1", "2", "3", "4", "5", "6", "7"}, pick, function(i) pick = i end)
page:status("That is", function()
  local o = my and shown()[pick]
  return o and BY[o.id].name .. " · " .. (my.sold[o.id] and "gone" or money(o.price) .. " · trust " .. o.trust .. " %") or "no offer"
end)
page:action("Buy it", function()
  local o = my and shown()[pick]
  local why = not o and "no offer with that number" or blocked(o)
  if why then return say(why) end
  vh.decide{title = BY[o.id].name, text = BY[o.id].about .. " · " .. SELLERS[o.seller][1] .. " · trust " .. o.trust .. " %", confirm = "Pay " .. money(o.price), on_answer = function(id) if id == "yes" then buy(o) end end}
end)
page:status("They are looking for", function() return my and plate(my.order) .. " · " .. (my.order.done and "done" or money(wage(my.order.pay))) or "-" end)
page:action("Bring them the car", acceptOrder)
page:action("Call it off", drop)
page:help("What you paid stays with the seller.")
cfg = page:settings({
  {id = "cheats", label = "Sellers can cheat", section = "Settings", default = true, help = "As often as their trust says. Off: whatever you pay for is there."},
  {id = "traps", label = "Police traps", default = true, help = "2 in 100 parcels at first, up to 40 in 100 when they watch you: one star, two at high heat."},
  {id = "time", label = "Time you have", min = 50, max = 300, step = 25, default = 100, unit = "%", help = "100 % is about four minutes for a near parcel, eight for a far one, and twelve for a car."},
  {id = "tell", label = "Notes when somebody writes", default = true},
  {id = "meet", label = "Meetings in person", default = true, help = "In testing. From the first deal on somebody comes in person: by day for the full price, at night for less, 15 % from the third good deal. They remember how you treat them. A trap shows by small signs, and you can turn back. Without experimental spawning nobody is to be seen, but the place works."},
  {id = "gang", label = "The street wants its share", default = true, help = "Where a street has a bad name, somebody wants a tenth, once a day at most. Needs the part Street life."},
  {id = "loot", label = "They keep what others bring", default = true, help = "In testing. What a big job or your dog brings home goes here first: sold at once, or for more to a buyer by the road. Off, too much heat or no room: you are paid by somebody else, as before."},
  {id = "fence", label = "A fence for things in your bag", default = false, help = "In testing. Takes valuables and what you have twice, for 30 to 60 % of what it is worth, six things a day. Paid only when it has left the bag."},
})
page:section("Try it")
page:action("Test: a new day", function() if my and not job then newDay(today()); say("new offers") end end)
