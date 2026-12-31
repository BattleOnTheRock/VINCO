-- Car trade: four used cars a day, looked at with a seller who has little patience, bargained for, put right and sold at a profit.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing: no viewing has been seen in the game yet.
--   the ads      four a day, 40 to 110 % of what the car is worth. A sentence in the ad may hint at what is wrong with it
--   the worth    ours, by the kind of car: the game's own price list can't be read from Lua, and we found no way to it
--   looking      yard.lua: the car and its seller by the road. Five things to check, time for two of them, then the price
--   your cars    two at once. Each stands where you bought it, and then where you park it; wash it, have it put right, sell it within three days
--   selling      an ad of your own brings one to three people: who hunts bargains, who looks at everything, who is in love
--   the people   folk.lua: sellers and buyers with names and a memory, regulars, and complaints about a fault you hid
--   the risk     a car may be stolen (its papers show it) or a dazzler with several faults. A stolen one is fetched by the police
--   money        purse.lua: up to $5,000 through the wallet, more through the account. "income" says what a car had cost you, so Economy
--                taxes the profit only
-- Events: "car_wanted" -> "car_offers" (what an ad shows, never the faults), sent again as soon as one of them is gone; "car_taken" {id}:
-- another mod sold it, so it is not for sale here any more. The phone has a page of the Browser; buyers ring through "phone_call" when
-- Phone apps is on, else through vh.call.

local ID = "car-trade"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local DAYS, MOST, PATIENCE = 3, 2, 2              -- game days to sell; cars at once; checks a seller waits for
local cfg
local page = vh.page("Car trade")
local function log(...) vh.log("car-trade: " .. string.format(...)) end
local function say(text) vh.notify("Car trade: " .. text) end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function whole(v) return math.floor(tonumber(v) or 0) end
local function minute() return S.minute() end
local locked = false                              -- in a cell ("custody"): nobody shows a car, nobody rings
local function money(v)
  local s = tostring(math.floor(v + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
  return "$" .. s
end
local function round(v) local s = v >= 10000 and 100 or v >= 1000 and 50 or 10 return math.max(10, math.floor(v / s + 0.5) * s) end

-- ---------------------------------------------------------------------------------------------------- the cars, and what they are worth
-- What a good one is worth, from how many deals on it is offered, the least share of the worth in an ad, and its models: names of the
-- menu's vehicle list with a factor.
local KINDS = {
  {id = "sedan", worth = 15000, deals = 0, least = 0.40, cars = {{"emperor", "Emperor", 0.6}, {"primo", "Primo", 0.75}, {"stanier", "Stanier", 0.8}, {"intruder", "Intruder", 0.9}, {"asterope2", "Asterope", 1.0}, {"feroci", "Feroci", 1.0}, {"blista2", "Blista", 0.8}, {"tailgater2", "Tailgater", 1.7}}},
  {id = "van", worth = 14000, deals = 0, least = 0.40, cars = {{"burrito", "Burrito", 1.0}, {"rumpo", "Rumpo", 0.9}, {"speedo", "Speedo", 1.0}, {"minivan", "Minivan", 0.7}, {"youga2", "Youga", 1.1}, {"moocher", "Moocher", 1.2}}},
  {id = "pickup", worth = 23000, deals = 0, least = 0.45, cars = {{"bison", "Bison", 1.0}, {"bobcatxl", "Bobcat XL", 0.9}, {"rancher", "Rancher", 0.7}, {"rebel", "Rebel", 0.8}, {"granger", "Granger", 1.1}, {"landstalker2", "Landstalker", 1.3}, {"cavalcade3", "Cavalcade", 1.4}, {"mesa", "Mesa", 0.9}}},
  {id = "muscle", worth = 38000, deals = 3, least = 0.60, cars = {{"buccaneer", "Buccaneer", 0.8}, {"chino", "Chino", 0.8}, {"dominator", "Dominator", 1.1}, {"gauntlet4", "Gauntlet", 1.2}, {"phoenix", "Phoenix", 0.8}, {"ruiner", "Ruiner", 0.9}, {"stallion", "Stallion", 1.0}, {"vamos", "Vamos", 1.1}}},
  {id = "sports", worth = 58000, deals = 6, least = 0.70, cars = {{"banshee", "Banshee", 1.2}, {"comet7", "Comet", 1.3}, {"coquette", "Coquette", 1.2}, {"elegy", "Elegy", 0.9}, {"futo", "Futo", 0.5}, {"sultan", "Sultan", 0.6}, {"growler", "Growler", 1.1}, {"jugular", "Jugular", 1.2}}},
  {id = "classic", worth = 72000, deals = 10, least = 0.75, cars = {{"cheetah2", "Cheetah Classic", 1.3}, {"coquette2", "Coquette Classic", 1.1}, {"infernus2", "Infernus Classic", 1.3}, {"manana", "Manana", 0.5}, {"mambagt", "Mamba GT", 1.2}}},
}
-- cost: to put it right, off: what is missing from the worth as long as it is there; both as a share of the worth. check: where it shows.
local FAULTS = {
  engine = {text = "The engine is tired", fine = "The engine is dry and runs evenly", cost = 0.08, off = 0.17, check = "engine", hint = "Runs a little rough when it is cold."},
  tyres = {text = "All four tyres are done", fine = "Good tyres, all of one make", cost = 0.02, off = 0.05, check = "tyres", hint = "Nearly new tyres, I think."},
  crash = {text = "There is filler under the paint: it had an accident", fine = "The paint is the same all over", cost = 0.06, off = 0.13, check = "paint", hint = "Freshly painted last week."},
  gears = {text = "The gearbox slips and the brakes pull to one side", fine = "It drives as it should", cost = 0.06, off = 0.14, check = "drive", hint = "Drives like a dream, best on a straight road."},
  stolen = {text = "The number in the papers is not the one on the car", fine = "The papers are in order", cost = 0, off = 0.35, check = "papers", hint = "Papers come later by post."},
}
local ORDER = {"engine", "tyres", "crash", "gears", "stolen"}
local HARMLESS = {"One careful owner, my aunt.", "Must go this week, I am moving.", "Never seen a winter.", "Smells of oranges, no idea why.", "Radio works, all three stations.", "Only for serious people, please.", "It has always been parked in the shade."}
local SELLERS = {"Marisol", "Dwight", "Teresa", "Ray", "Odette", "Hank", "Yolanda", "Gus", "Pearl", "Emilio", "Ruth", "Clyde"}
local BUYERS = {
  {id = "hunter", name = "A bargain hunter", pays = {78, 90}, finds = 40, text = "I have cash, and I have three others to look at today. What is the last price?"},
  {id = "careful", name = "A careful one", pays = {92, 103}, finds = 75, text = "I brought a torch and a list. May I?"},
  {id = "love", name = "Somebody in love with it", pays = {100, 112}, finds = 15, text = "My father had one like this. The same colour. Is it really for sale?"},
}
local BY = {}
for _, k in ipairs(KINDS) do for _, c in ipairs(k.cars) do BY[c[1]] = {model = c[1], name = c[2], worth = round(k.worth * c[3]), kind = k} end end

local function left(c)                            -- the share of the worth its faults leave
  local f = 1
  for id in pairs(c.faults) do f = f * (1 - FAULTS[id].off) end
  return f
end
-- What Car care has told of one of yours since you bought it (c.life, further down): the share of the worth that this leaves, and why.
-- Each crash takes 3 %, 15 at most; each 80 km without a service 4 %, 8 at most. Looked after and hardly a crash: 3 % more.
local function history(l)
  if type(l) ~= "table" then return 1 end
  local crashes, services = l.crashes or 0, l.services or 0
  local missed = math.max(0, math.floor((l.km or 0) / 80) - services)
  local off = math.min(15, 3 * crashes) + math.min(8, 4 * missed)
  if off > 0 then
    local why = {}
    if crashes > 0 then why[1] = crashes == 1 and "one crash" or crashes .. " crashes" end
    if missed > 0 then why[#why + 1] = services == 0 and "never serviced" or "a service is missing" end
    return 1 - off / 100, table.concat(why, ", ") .. ": " .. off .. " % less"
  end
  if services > 0 then return 1.03, "well looked after: 3 % more" end
  return 1
end
local function past(c) local _, why = history(c.life) return why end
local function shows(c) return BY[c.model].worth * (0.45 + 0.55 * c.state) * history(c.life) end      -- to somebody who sees only the outside
local function worth(c) return shows(c) * left(c) end                               -- with everything that is wrong
local function fixCost(c)                         -- the faults you know of, and the dents
  local sum = BY[c.model].worth * (1 - c.state) * 0.4
  for id in pairs(c.faults) do if c.known[id] and id ~= "stolen" then sum = sum + BY[c.model].worth * FAULTS[id].cost end end
  return round(sum)
end
local function dealerPrice(c) return round(worth(c) * 0.6) end

-- ---------------------------------------------------------------------------------------------------- what we remember, for each character
local who, my = nil, nil
local folk                                        -- folk.lua
local DONE = {}
local function save() if who then vh.store.set("who_" .. who, my) end end
local function dice(seed)                         -- the same four all day, also after a restart
  local x = (seed * 2654435761 + 12345) & 0x7FFFFFFF
  local function roll(a, b) x = (x * 1103515245 + 12345) & 0x7FFFFFFF return a + (x >> 8) % (b - a + 1) end
  roll(1, 2); roll(1, 2)
  return roll
end
-- New ads want a day that was lived: 40 minutes of play since the last ones. Else a week in bed would bring thirty cars.
local LIVED = 2400
local lived = tonumber(vh.store.get("lived", LIVED)) or LIVED
local livedKept = lived                           -- what the store has: written once a minute and when the part stops, not every 20 s
local function livedTick()
  if lived >= LIVED or vh.paused() then return end
  lived = lived + 20
  if math.abs(lived - livedKept) >= 60 or lived >= LIVED then livedKept = lived; vh.store.set("lived", lived) end
end
vh.every(20000, function() livedTick() end)
local function newAds()                           -- the four of this day
  local roll, used, open, out = dice(my.salt + S.day() * 13), {}, {}, {}
  my.ads, my.day = {}, S.day()
  for _, k in ipairs(KINDS) do if my.deals >= k.deals then open[#open + 1] = k end end
  while #my.ads < 4 do
    local kind = #my.ads == 0 and KINDS[roll(1, 3)] or open[roll(1, #open)]      -- the first one is always something for a start
    local car = kind.cars[roll(1, #kind.cars)]
    if not used[car[1]] then
      used[car[1]] = true
      local dazzler = roll(1, 100) <= 12          -- shines, and has two or three faults
      local a = {id = my.day .. "-" .. #my.ads + 1, model = car[1], state = dazzler and roll(90, 98) / 100 or roll(48, 96) / 100, faults = {}, known = {}, seller = SELLERS[roll(1, #SELLERS)], checked = {}, asked = 0}
      for _, id in ipairs(ORDER) do if id ~= "stolen" and roll(1, 100) <= (dazzler and 75 or 22) then a.faults[id] = true end end
      local share = roll(math.floor(kind.least * 100) + 22, 112) / 100
      if cfg.stolen and roll(1, 100) <= (share < 0.75 and 22 or 4) then a.faults.stolen = true; share = share * 0.85 end
      a.price = round(clamp(shows(a) * share, BY[a.model].worth * kind.least, BY[a.model].worth * 1.1))
      local hints = {}
      for _, id in ipairs(ORDER) do if a.faults[id] then hints[#hints + 1] = FAULTS[id].hint end end
      a.note = #hints > 0 and roll(1, 100) <= 55 and hints[roll(1, #hints)] or HARMLESS[roll(1, #HARMLESS)]
      my.ads[#my.ads + 1] = a
      out[#out + 1] = a.model .. " " .. a.price
    end
  end
  save()
  log("day %d: %s", my.day, table.concat(out, ", "))
end
local function marks(t) local out = {} for _, id in ipairs(ORDER) do if type(t) == "table" and t[id] then out[id] = true end end return out end
local function mine()                             -- of the character you are now, with the ads of today
  local p = S.me()
  if not p or not cfg or not folk then return my end
  local key = string.format("%X", vh.model_key(p) or 0)
  if key ~= who then
    who = key
    local s = vh.store.get("who_" .. key, nil)
    s = type(s) == "table" and s or {}
    local loaded = {deals = math.max(0, whole(s.deals)), profit = whole(s.profit), best = whole(s.best), cars = {}, ads = {}, day = tonumber(s.day), salt = tonumber(s.salt) or math.random(1, 9999) * 100}
    folk.load(loaded, s)
    my = loaded
    for _, c in ipairs(type(s.cars) == "table" and s.cars or {}) do
      if type(c) == "table" and BY[c.model] and #my.cars < MOST and tonumber(c.state) then
        my.cars[#my.cars + 1] = {id = tostring(c.id), model = c.model, state = clamp(c.state, 0, 1), faults = marks(c.faults), known = marks(c.known), paid = math.max(1, whole(c.paid)), spent = math.max(0, whole(c.spent)), due = whole(c.due), clean = c.clean == true, looked = c.looked == true,
          at = type(c.at) == "table" and tonumber(c.at.x) and tonumber(c.at.y) and {x = c.at.x, y = c.at.y, z = tonumber(c.at.z) or 0, h = tonumber(c.at.h) or 0} or nil, wreck = c.wreck == true or nil,
          work = tonumber(c.work), life = type(c.life) == "table" and c.life or nil, sale = type(c.sale) == "table" and tonumber(c.sale.price) and {price = whole(c.sale.price), wait = tonumber(c.sale.wait) or 60, n = clamp(whole(c.sale.n), 0, 4)} or nil}
      end
    end
    for _, a in ipairs(type(s.ads) == "table" and s.ads or {}) do
      if type(a) == "table" and BY[a.model] and tonumber(a.state) and whole(a.price) > 0 and #my.ads < 4 then
        my.ads[#my.ads + 1] = {id = tostring(a.id), model = a.model, state = clamp(a.state, 0, 1), faults = marks(a.faults), known = marks(a.known), checked = type(a.checked) == "table" and a.checked or {}, seller = tostring(a.seller), note = tostring(a.note), price = whole(a.price), asked = whole(a.asked), heard = a.heard == true or nil, gone = a.gone == true}
      end
    end
  end
  if #my.ads == 0 or my.day ~= S.day() and lived >= LIVED then lived, livedKept = 0, 0; vh.store.set("lived", 0); newAds() end
  return my
end
local function adOf(id) for _, a in ipairs(my.ads) do if a.id == id then return a end end end
local function carOf(id) for i, c in ipairs(my.cars) do if c.id == id then return c, i end end end
-- Car care knows a car by its model only: what it had counted before you bought this one is asked for once and taken off.
local asked = {}                                  -- model key -> until when an answer is about what was before
local LIFE = {"km", "crashes", "services"}
local function keyOf(c) local k = vh.find_model(c.model) return k and tostring(k) end
local function askLife(c)
  c.life = {km = 0, crashes = 0, services = 0}
  local key = keyOf(c)
  if key then asked[key] = {id = c.id, till = vh.ticks() + 3000}; vh.emit("car_life_ask", {key = key}) end
end
vh.on("car_life", function(_, v)
  if not my or type(v) ~= "table" or v.key == nil then return end
  local key, now = tostring(v.key):match("^[^/]+"), {}
  local a = asked[key]
  asked[key] = nil
  for _, k in ipairs(LIFE) do now[k] = math.max(0, tonumber(v[k]) or 0) end
  for _, c in ipairs(my.cars) do
    if keyOf(c) == key then
      if not c.life or a and a.id == c.id and vh.ticks() <= a.till then c.life = {km = 0, crashes = 0, services = 0, before = now}
      else for _, k in ipairs(LIFE) do c.life[k] = math.max(0, now[k] - (c.life.before and c.life.before[k] or 0)) end end
      log("%s: %d km, %d crashes, %d services since it is yours", c.model, c.life.km // 1, c.life.crashes // 1, c.life.services // 1)
    end
  end
  save()
end)
local function name(c) return BY[c.model].name end

-- ---------------------------------------------------------------------------------------------------- what others may know of it
local function tellOffers()
  local list = {}
  for _, a in ipairs(my.ads) do if not a.gone then list[#list + 1] = {id = a.id, model = a.model, name = name(a), price = a.price, state = math.floor(a.state * 100), note = a.note, seller = a.seller} end end
  vh.emit("car_offers", {from = ID, list = list})
end
local function setGone(a, gone)                   -- sold, here or elsewhere: everybody who shows it hears that at once
  if (a.gone == true) == gone then return end
  a.gone = gone
  save()
  tellOffers()
end
vh.on("car_wanted", function() if mine() then tellOffers() end end)

-- ---------------------------------------------------------------------------------------------------- money
local P = load(vh.read_file("purse.lua"), "=purse")()(vh, ID, DONE, minute)
-- A payment that arrives while you are the other character belongs to the one who made it: into that store, not to whoever you are now.
local function elsewhere(w, fn)
  if not w.who or w.who == who then return false end
  local s = vh.store.get("who_" .. w.who, nil)
  if type(s) ~= "table" then return false end
  s.cars, s.ads = type(s.cars) == "table" and s.cars or {}, type(s.ads) == "table" and s.ads or {}
  fn(s)
  vh.store.set("who_" .. w.who, s)
  log("booked for the other character: %s", tostring(w.kind))
  return true
end
local function among(list, id) for i, x in ipairs(list) do if x.id == id then return x, i end end end
local yard                                        -- yard.lua
local receipts                                    -- receipts.lua: an older save gives the money back, so what it paid for is asked about
local function buyWhy(a)
  if not a or a.gone then return "It is sold" end
  if locked then return "Not while you are locked up" end
  if #my.cars >= MOST then return "Two cars at once are the most" end
  if P.busy() then return "Your last payment is still on its way" end
  if (vh.cash() or 0) < a.price and (not vh.has("bank") or (vh.bank() or 0) <= a.price) then return "Not enough money" end
end
local function buy(a)
  local why = buyWhy(a) or P.pay(a.price, {kind = "buy", who = who, id = a.id, ad = {seller = a.seller, model = a.model, state = a.state, faults = a.faults, known = a.known, price = a.price}, untaxed = true, text = name(a)})
  if why then say("not bought: " .. why) else setGone(a, true) end      -- yours, or kept for you until the bank has booked it
  return why
end
function DONE.buy(w, ok)
  if not mine() then return end
  if elsewhere(w, function(s)
    local a = among(s.ads, w.id)
    if a then a.gone = ok end
    if ok then s.cars[#s.cars + 1] = {id = tostring(w.id), model = w.ad.model, state = w.ad.state, faults = w.ad.faults, known = w.ad.known, paid = w.ad.price, spent = 0, due = S.day() + DAYS}; vh.emit("expense", {from = ID, what = BY[w.ad.model].name, sum = w.ad.price, kind = "firm", free = true, t = minute()}) end
  end) then return end
  local a = adOf(w.id)
  if not ok then
    if a then setGone(a, false) end
    return say("the bank did not book it, so the car is still for sale")
  end
  local c = {id = tostring(w.id), model = w.ad.model, state = w.ad.state, faults = marks(w.ad.faults), known = marks(w.ad.known), paid = w.ad.price, spent = 0, due = S.day() + DAYS}
  my.cars[#my.cars + 1] = c
  vh.emit("car_bought", {from = ID, model = c.model, name = name(c), sum = c.paid, trade = true, t = minute()})      -- trade: stock, it needs no papers of yours
  askLife(c)
  folk.bought(w.ad.seller)
  save()
  S.date("car-" .. c.id, "Sell the " .. name(c), c.due, 12)
  vh.emit("expense", {from = ID, what = name(c), sum = c.paid, kind = "firm", free = true, t = minute()})
  log("bought: %s for %d, worth %d, faults: %s", c.model, c.paid, math.floor(worth(c)), next(c.faults) and "yes" or "none")
  vh.note{kind = "receipt", title = "Car trade", text = name(c) .. " is yours. Sell it within three days", amount = "- " .. money(c.paid)}
  yard.bought(c)
  receipts.bought("car", c.paid, name(c), {id = c.id}, "car-" .. c.id)
end
local function fixWhy(c)
  if c.work then return "It is in the workshop" end
  if c.sale then return "Take the ad down first" end
  if P.busy() then return "Your last payment is still on its way" end
  if fixCost(c) <= 10 then return "Nothing you know of is wrong with it" end
end
local function fix(c)
  local sum = fixCost(c)
  local why = fixWhy(c) or P.pay(sum, {kind = "fix", who = who, id = c.id, cost = sum, text = "Repair, " .. name(c)})
  if why then say("not put right: " .. why) end
end
function DONE.fix(w, ok)
  if mine() and elsewhere(w, function(s) local c = among(s.cars, w.id) if c and ok then c.spent, c.work = whole(c.spent) + w.cost, 120; vh.emit("expense", {from = ID, what = "repair, " .. tostring(BY[c.model] and BY[c.model].name), sum = w.cost, kind = "firm", t = minute()}) end end) then return end
  local c = mine() and carOf(w.id)
  if not c then return end
  if not ok then return say("the bank did not book it, so nobody has started") end
  receipts.bought("fix", w.cost, "Repair, " .. name(c), {id = c.id, state = c.state, faults = marks(c.faults), known = marks(c.known), looked = c.looked == true, spent = c.spent})
  c.spent, c.work = c.spent + w.cost, 120
  yard.away(c)
  vh.emit("expense", {from = ID, what = "repair, " .. name(c), sum = w.cost, kind = "firm", t = minute()})
  save()
  vh.note{kind = "receipt", title = "Car trade", text = name(c) .. " is in the workshop for two minutes", amount = "- " .. money(w.cost)}
end
local function lookOver(c)                        -- an expert finds everything
  if c.looked then return say("that has been done") end
  local sum = 150
  local ok, why = vh.cash_take(sum)
  if not ok then return say("not paid: " .. tostring(why)) end
  vh.emit("expense", {from = ID, what = "an expert, " .. name(c), sum = sum, kind = "firm", t = minute()})
  receipts.bought("fix", sum, "An expert, " .. name(c), {id = c.id, state = c.state, faults = marks(c.faults), known = marks(c.known), looked = false, spent = c.spent})
  c.looked, c.spent = true, c.spent + sum
  local found = {}
  for _, id in ipairs(ORDER) do if c.faults[id] then c.known[id] = true; found[#found + 1] = FAULTS[id].text end end
  save()
  say(#found > 0 and table.concat(found, ". ") or "the expert finds nothing wrong with it")
end
local function removeCar(c, sold)
  local _, i = carOf(c.id)
  if i then table.remove(my.cars, i) end
  S.undate("car-" .. c.id)
  yard.away(c, sold)
  save()
end
local function sellWhy(c) return c.work and "It is in the workshop" or P.busy() and "Your last payment is still on its way" or nil end
local function sell(c, sum, buyer, quiet, more)   -- it changes hands once the money is there. more: for folk.lua, {sort, hidden, missed, fair}
  local w = {kind = "sold", who = who, id = c.id, got = sum, buyer = buyer, text = name(c)}
  for k, v in pairs(more or {}) do w[k] = v end
  local why = sellWhy(c) or P.into(sum, w)
  if why and not quiet then say("not sold: " .. why) end
  return why
end
function DONE.sold(w, ok)
  if mine() and elsewhere(w, function(s)
    local c, i = among(s.cars, w.id)
    if not c or not ok then return end
    local cost = whole(c.paid) + whole(c.spent)
    table.remove(s.cars, i)
    s.deals, s.profit = whole(s.deals) + 1, whole(s.profit) + w.got - cost
    vh.emit("income", {from = ID, what = BY[c.model].name, sum = w.got, kind = "sale", cost = cost, t = minute()})
  end) then return end
  local c = mine() and carOf(w.id)
  if not c then return end
  if not ok then return say("the money never came, so the car is still yours") end
  local cost = c.paid + c.spent
  local gain = w.got - cost
  vh.emit("income", {from = ID, what = name(c), sum = w.got, kind = "sale", cost = cost, t = minute()})
  my.deals, my.profit, my.best = my.deals + 1, my.profit + gain, math.max(my.best, gain)
  log("sold: %s for %d to %s, paid %d, spent %d, %d %%", c.model, w.got, tostring(w.buyer), c.paid, c.spent, math.floor(gain * 100 / cost))
  removeCar(c, true)
  c.sale = nil
  folk.sold(c, {who = tostring(w.buyer), kind = w.sort, got = w.got, gain = gain, hidden = w.hidden, missed = w.missed, fair = w.fair})
  save()
  receipts.sold("sold", w.got, name(c), {car = c, gain = gain}, "car-" .. c.id)
  for _, k in ipairs(KINDS) do if k.deals == my.deals and k.deals > 0 then say("your name gets around: " .. ({muscle = "muscle cars", sports = "sports cars", classic = "classics"})[k.id] .. " are in the ads from tomorrow") end end
  vh.note{kind = "receipt", title = "Car trade", text = name(c) .. " is sold, " .. (gain >= 0 and money(gain) .. " of it is profit" or money(-gain) .. " less than it cost you"), amount = "+ " .. money(w.got)}
end

receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
  car = {has = function(d) return mine() and carOf(d.id) ~= nil end, undo = function(d)
    removeCar(carOf(d.id))
    local a = adOf(d.id)
    if a then setGone(a, false) end               -- still the same day: it is in the paper again
  end},
  sold = {undo = function(d)
    if not mine() or #my.cars >= MOST then return false end
    if carOf(d.car.id) then return end
    folk.undo(d.car.id)
    d.car.due = math.max(whole(d.car.due), S.day() + 1)
    my.cars[#my.cars + 1] = d.car
    my.deals, my.profit = math.max(0, my.deals - 1), my.profit - whole(d.gain)
    save()
    S.date("car-" .. d.car.id, "Sell the " .. name(d.car), d.car.due, 12)
  end},
  fix = {has = function(d) return mine() and carOf(d.id) ~= nil end, undo = function(d)      -- as it was before the workshop or the expert
    local c = carOf(d.id)
    c.state, c.faults, c.known, c.looked, c.spent, c.work = d.state, marks(d.faults), marks(d.known), d.looked == true, whole(d.spent), nil
    save()
  end},
})

-- ---------------------------------------------------------------------------------------------------- your own ad, and who rings
local STEPS = {{"Low", 0.92}, {"Fair", 1.0}, {"High", 1.1}}
local function adPrice(c, step) return round(shows(c) * STEPS[step][2] * (c.clean and 1.04 or 1)) end
local function advertise(c, step)
  local no = sellWhy(c)
  if no then return say(no) end
  if c.sale then return say("there is an ad for it already") end
  c.sale = {price = adPrice(c, step), wait = math.random(60, 150), n = folk.ringers(4 - step)}
  save()
  say(name(c) .. " is in the paper for " .. money(c.sale.price) .. ". Somebody will ring you")
end
local function adDown(c) c.sale = nil; save(); say("the ad is gone") end
local function buyerFor(c)
  local r = math.random(100)
  if c.clean and c.state > 0.8 and r <= 35 then return BUYERS[3] end
  return r <= 65 and BUYERS[2] or BUYERS[1]
end
-- What somebody offers. V remembers their share of the price and what they have found, so that asking again changes nothing by chance.
-- A fault nobody finds costs nothing, one you tell them of what it costs, one they find a third more. nil: the papers are wrong.
local function offerFor(c, b, v, told)
  if not v.share then
    v.share, v.found = math.random(b.pays[1], b.pays[2]) / 100, {}
    for _, id in ipairs(ORDER) do if c.faults[id] and math.random(100) <= b.finds then v.found[id] = true end end
  end
  local sum = shows(c) * v.share * (c.clean and 1.04 or 1)
  for id in pairs(c.faults) do
    local tell = told and c.known[id]
    if id == "stolen" and (v.found[id] or tell) then return nil end
    if v.found[id] then sum = sum * (1 - FAULTS[id].off * 1.3) elseif tell then sum = sum * (1 - FAULTS[id].off * 0.8) end
  end
  return round(math.min(sum, c.sale and c.sale.price * (b.id == "love" and 1.02 or 1) or sum))
end
local function takeBack(c)                        -- a buyer has the money again, and you the car
  if carOf(c.id) then return end
  c.due, c.sale, c.work, c.told = S.day() + DAYS, nil, nil, nil
  my.cars[#my.cars + 1] = c
  save()
  S.date("car-" .. c.id, "Sell the " .. name(c), c.due, 12)
end
local ring                                        -- the call that runs: {car, buyer, at, rang, missed}
local function afterBuyer(c)                      -- one of those who ring has been here, or did not come
  if not c.sale then return end
  if c.sale.n <= 0 then c.sale = nil; say("nobody rings any more about the " .. name(c) .. ". Try another price") else c.sale.wait = math.random(60, 150) end
  save()
end
local function answered(id)
  local r = ring
  ring = nil
  local c = r and carOf(r.car)
  if not c or not c.sale then return end
  if id == "come" then
    local why = yard.sale(c, r.buyer)
    if why then say(why); c.sale.wait = 60 else c.sale.n = c.sale.n - 1 end
    return save()
  end
  if id == "sold" then return adDown(c) end
  if id == nil then c.sale.n = c.sale.n - 1 end
  afterBuyer(c)
end
local ANSWERS = {{id = "come", text = "Come and see it"}, {id = "later", text = "Another day"}, {id = "sold", text = "It is not for sale any more"}}
local function callFor(c)
  local this = {car = c.id, buyer = folk.caller(buyerFor(c)), at = vh.ticks()}
  ring = this
  local text = "I saw your ad for the " .. name(c) .. ". Is it still there?" .. (this.buyer.reason ~= "" and " " .. this.buyer.reason or "")
  vh.emit("phone_call", {from = ID, id = "buyer", name = this.buyer.name, text = text, voice = text .. " Ring me back.", answers = ANSWERS})
  vh.after(600, function()                        -- without the part Phone apps nobody has said "phone_rings"
    if ring ~= this or this.rang then return end
    local ok = vh.call{name = this.buyer.name, text = text, yes = ANSWERS[1].text, no = ANSWERS[2].text, seconds = 25, on_answer = function(id) if ring == this then answered(id == "yes" and "come" or id == "no" and "later" or nil) end end}
    if not ok then ring = nil; if c.sale then c.sale.wait = 30 end end
  end)
end
local complaint                                   -- the call of somebody who complains: {id, rang}
vh.on("phone_rings", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if tostring(v.id):find("^claim:") then if complaint then complaint.rang = true end
  elseif ring then ring.rang = true end
end)
local function callAbout(k, text, options)        -- through Phone apps, else yes or no; without an answer the letter stays
  local this, answers = {id = k.id}, {}
  complaint = this
  for i, o in ipairs(options) do answers[i] = {id = o.act, text = o.text, right = o.right, why = o.why} end
  vh.emit("phone_call", {from = ID, id = "claim:" .. k.id, name = k.who, text = text, voice = text .. " Ring me back.", answers = answers})
  vh.after(600, function()
    if complaint ~= this or this.rang then return end
    vh.call{name = k.who, text = text:sub(1, 250), yes = "I pay for it", no = "I will think about it", seconds = 25, on_answer = function(id) if complaint == this then complaint = nil; if id == "yes" then folk.answer(k.id, "repair") end end end}
  end)
end
vh.on("phone_answer", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  local about = tostring(v.id):match("^claim:(.+)$")
  if about then complaint = nil; if not v.missed and mine() then folk.answer(about, tostring(v.answer)) end return end
  if v.missed then if ring then ring.missed = true end return end      -- they can be rung back for ten minutes
  if not ring then return say("they have found another one") end
  answered(tostring(v.answer))
end)

-- ---------------------------------------------------------------------------------------------------- the yard, and the days
local stand = load(vh.read_file("stand.lua"), "=stand")()(vh, S, function(text) log("%s", text) end)
local free = load(vh.read_file("free.lua"), "=free")()(vh, S)
folk = load(vh.read_file("folk.lua"), "=folk")()(vh, S, {ID = ID, FAULTS = FAULTS, ORDER = ORDER, DONE = DONE, say = say, log = log, money = money, clamp = clamp, round = round, name = name, save = save, pay = P.pay, busy = P.busy, takeBack = takeBack, call = callAbout,
  my = function() return my end, cfg = function() return cfg end, room = function() return MOST - #my.cars end, known = function(m) return BY[m] ~= nil end, worthOf = function(m) return BY[m].worth end})
yard = load(vh.read_file("yard.lua"), "=yard")()(vh, S, {ID = ID, FAULTS = FAULTS, ORDER = ORDER, PATIENCE = PATIENCE, say = say, log = log, money = money, clamp = clamp, name = name, round = round, save = save, stand = stand, free = free, cfg = function() return cfg end,
  deals = function() return my and my.deals or 0 end, carOf = function(id) return my and (carOf(id)) end, cars = function() return my and my.cars or {} end, buy = buy, buyWhy = buyWhy, setGone = setGone, sell = sell, sellWhy = sellWhy, offerFor = offerFor, past = past, afterBuyer = afterBuyer, folk = folk, locked = function() return locked end})
-- Whoever shows one of these cars asks what is wrong with it, when somebody looks at it or has bought it: the same car has the same faults
-- wherever you find it. In the words of Market apps; a wrong number in the papers has no word there.
local WORDS = {engine = "engine", tyres = "tyres", crash = "frame", gears = "gears"}
vh.on("car_facts_ask", function(_, v)
  local a = type(v) == "table" and mine() and adOf(tostring(v.id))
  if not a then return end
  local list = {}
  for _, id in ipairs(ORDER) do if a.faults[id] and WORDS[id] then list[#list + 1] = WORDS[id] end end
  vh.emit("car_facts", {from = ID, id = a.id, faults = list})
end)
vh.on("car_taken", function(_, v)                 -- another mod sold it: not a second time here
  local a = type(v) == "table" and mine() and adOf(tostring(v.id))
  if not a or a.gone then return end
  log("taken: %s was sold elsewhere", a.id)
  setGone(a, true)
  yard.taken(a.id)
end)
local lastDay
local function overdue(today)                     -- three days are over: a dealer takes it, once a payment or a buyer is through
  for _, c in ipairs(my.cars) do
    if c.due - today > DAYS then c.due = today + DAYS; save() end      -- an older save: the days begin again
    -- not out of the workshop: the repair is paid, so it is finished first (two minutes) and the dealer pays for a car that was put right
    if today >= c.due and not c.work and not P.busy() and yard.busy() ~= c.id and vh.ticks() - (c.triedAt or -1e9) > 60000 then
      c.triedAt, c.sale = vh.ticks(), nil
      if not c.told then c.told = true; say("the three days for the " .. name(c) .. " are over. A dealer takes it") end
      return sell(c, dealerPrice(c), "a dealer", true)
    end
  end
end
local function police(today)                      -- a new day: is one of them looked for
  for i = #my.cars, 1, -1 do
    local c = my.cars[i]
    if c.faults.stolen and cfg.stolen and not P.busy() and yard.busy() ~= c.id and math.random(100) <= 45 then
      local knew = c.known.stolen == true
      removeCar(c)
      vh.emit("offence", {id = ID .. ":" .. S.minute() .. ":" .. c.id, from = ID, what = "a stolen car in your yard", grade = knew and 2 or 1, seen = "officer", evidence = knew and 60 or 35, fine = knew and 900 or 250, area = S.area(), day = today})
      vh.emit("mail", {from = ID, sender = "Leonida police", subject = "A stolen car", text = "The " .. name(c) .. " in your yard was stolen. It is back with its owner. " .. (knew and "You could have known: the papers did not fit." or "We believe that you did not know, this time.")})
      say("the police have fetched the " .. name(c) .. ": it was stolen")
    end
  end
end
local function aDayMore()                         -- a cell or a mission held you: nobody sells a car from there, at least a day is left
  for _, c in ipairs(my.cars) do c.due = math.max(c.due, S.day() + 1) end
  for _, k in ipairs(my.claims) do if k.till then k.till = math.max(k.till, S.day() + 1) end end
  save()
end
local kept, moved, story = 0, false, false        -- moved: a time that is left went on, so the store is worth a write
vh.every(1000, function()
  if not mine() then return end
  local now, today = vh.ticks(), S.day()
  P.tick(now)
  if vh.has("mission") and vh.mission() then story = true return end
  if vh.paused() then return end
  if story then story = false; aDayMore() end
  if lastDay and lastDay ~= today then police(today) end
  lastDay = today
  if locked then return end                       -- the days stand still in a cell, see "custody"
  overdue(today)
  folk.tick(ring ~= nil or yard.busy() ~= nil)
  for _, c in ipairs(my.cars) do
    if c.work then
      c.work, moved = c.work - 1, true
      if c.work <= 0 then
        c.work, c.state, c.wreck = nil, 1, nil
        for id in pairs(marks(c.known)) do if id ~= "stolen" then c.faults[id], c.known[id] = nil, nil end end
        save()
        say(name(c) .. " is ready. " .. (c.looked and "Everything is in order" or "What nobody has found is still wrong with it") .. ". It stands where it stood")
      end
    elseif c.sale and not ring and not yard.busy() then
      c.sale.wait, moved = c.sale.wait - 1, true
      if c.sale.wait <= 0 then if S.free() then callFor(c) else c.sale.wait = 20 end end
    end
  end
  if ring and now - ring.at > (ring.missed and 600000 or 60000) then answered(nil) end
  kept = kept + 1
  if kept >= 60 then kept = 0; if moved then moved = false; save() end end      -- the time that is left
end)
vh.on("custody", function(_, v)
  if type(v) ~= "table" then return end
  local was = locked
  locked = v.on == true
  if locked then ring = nil; yard.stop("you are locked up")
  elseif was and mine() then aDayMore() end
end)
vh.on("contacts_ask", function()
  if not mine() then return end
  local list = {}
  folk.contacts(list)
  if #list > 0 then vh.emit("contacts", {from = ID, list = list}) end
end)
vh.on("contact_call", function(_, v)
  local id = type(v) == "table" and (v.from == nil or v.from == ID) and tostring(v.id):match("^claim:(.+)$")
  if id and mine() then folk.answer(id, tostring(v.act)) end
end)
vh.on("player_spawned", function() ring, complaint = nil, nil; yard.stop("the game was loaded"); mine() end)
vh.on("player_died", function() yard.stop("you are down") end)
vh.on_stop(function() yard.stop("switched off"); vh.store.set("lived", lived); save() end)
vh.on("date_ask", function() if mine() then for _, c in ipairs(my.cars) do S.date("car-" .. c.id, "Sell the " .. name(c), c.due, 12) end end end)

-- ---------------------------------------------------------------------------------------------------- on the phone
local function stateWord(s) return s >= 0.9 and "like new" or s >= 0.75 and "well kept" or s >= 0.6 and "used" or "battered" end
local function faultText(c)
  local out = {}
  for _, id in ipairs(ORDER) do if c.known[id] and c.faults[id] then out[#out + 1] = FAULTS[id].text end end
  return #out > 0 and table.concat(out, ". ") .. "." or nil
end
local function daysLeft(c) local d = c.due - S.day() return d <= 0 and "today" or d == 1 and "1 day left" or d .. " days left" end
vh.on("web_ask", function()
  if not mine() then return end
  local items, pages = {{kind = "head", text = "Used cars", right = my.deals .. (my.deals == 1 and " deal" or " deals"), sub = my.deals > 0 and "Profit so far: " .. (my.profit < 0 and "-" or "") .. money(math.abs(my.profit)) or "Buy, put right, sell"}, {kind = "section", text = "In the paper today"}}, {}
  local busy = yard.what()
  if busy then items[#items + 1] = {kind = "button", text = "Call it off: " .. busy, act = "off"} end
  folk.page(items, pages)
  for i, a in ipairs(my.ads) do
    items[#items + 1] = {text = name(a), sub = a.seller .. ", " .. stateWord(a.state), right = a.gone and "sold" or money(a.price), tone = a.gone and "quiet" or nil, open = "ad" .. i}
    local seen = {}
    for _, id in ipairs(ORDER) do if a.checked[FAULTS[id].check] then seen[#seen + 1] = a.faults[id] and FAULTS[id].text or FAULTS[id].fine end end
    pages["ad" .. i] = {{kind = "head", text = name(a), right = money(a.price), sub = a.seller .. ", " .. stateWord(a.state)}, {kind = "text", text = a.note}, #seen > 0 and {kind = "text", text = "You know: " .. table.concat(seen, ". ") .. "."} or {kind = "text", tone = "quiet", text = "A good one of these goes for about " .. money(BY[a.model].worth) .. "."},
      {kind = "button", text = "Go and look at it", act = "view:" .. a.id, why = a.gone and "It is sold" or folk.refuses(a) or yard.why()}}
    local p = pages["ad" .. i]
    p[#p + 1] = a.heard and {kind = "text", text = a.seller .. ": " .. folk.reason(a).text} or {kind = "button", text = "Ask why it is for sale", act = "why:" .. a.id, why = a.gone and "It is sold" or nil}
  end
  items[#items + 1] = {kind = "section", text = "Your cars, " .. #my.cars .. " of " .. MOST}
  for i, c in ipairs(my.cars) do
    items[#items + 1] = {text = name(c), sub = c.work and "In the workshop" or c.sale and "For sale at " .. money(c.sale.price) or stateWord(c.state), right = daysLeft(c), open = "car" .. i}
    local p = {{kind = "head", text = name(c), right = daysLeft(c), sub = "Cost you " .. money(c.paid + c.spent) .. " so far"}, {kind = "bar", text = "State", right = math.floor(c.state * 100) .. " %", value = c.state},
      {kind = "text", text = (faultText(c) or (c.looked and "Nothing is wrong with it." or "You know of nothing that is wrong with it. That does not mean much.")) .. (past(c) and " What it went through counts: " .. past(c) .. "." or "")},
      {kind = "text", text = "Where it stands: " .. yard.where(c) .. "."},
      {kind = "button", text = "Have an expert look at it, $150", act = "look:" .. c.id, why = c.looked and "Done" or nil},
      {kind = "button", text = "Put it right, " .. money(fixCost(c)), act = "fix:" .. c.id, why = fixWhy(c), confirm = "Pay " .. money(fixCost(c)) .. "? It takes two minutes."}}
    if c.sale then p[#p + 1] = {kind = "button", text = "Take the ad down", act = "down:" .. c.id}
    else for k, s in ipairs(STEPS) do p[#p + 1] = {kind = "button", text = s[1] .. " price: " .. money(adPrice(c, k)), sub = ({"Three people ring", "Two people ring", "One rings, if you are lucky"})[k], act = "sell" .. k .. ":" .. c.id, why = sellWhy(c)} end end
    p[#p + 1] = {kind = "button", text = "A dealer takes it for " .. money(dealerPrice(c)), act = "dealer:" .. c.id, why = sellWhy(c), confirm = "Sell it for " .. money(dealerPrice(c)) .. " at once?"}
    pages["car" .. i] = p
  end
  if #my.cars == 0 then items[#items + 1] = {kind = "text", text = "None yet. You can have two at once, for three days each."} end
  items[#items + 1] = {kind = "text", text = "New ads come once a day, after 40 minutes of play at the earliest."}
  vh.emit("web_site", {from = ID, id = "cars", name = "Used cars", about = "Look, bargain, put right, sell", items = items, pages = pages})
end)
local function view(a) local why = a.gone and "it is sold" or yard.view(a) if why then say(why) end end
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or not mine() then return end
  local act = tostring(v.act)
  if act == "off" then return yard.stop("called off") end
  local what, id = act:match("^(%w+):(.+)$")
  local a, c = id and adOf(id), id and carOf(id)
  if id and folk.answer(id, what) then return end
  if what == "why" and a then return say(a.seller .. ": " .. folk.ask(a)) end
  if what == "view" and a then return view(a) end
  if not c then return say("it is not there any more") end
  if what == "look" then lookOver(c) elseif what == "fix" then fix(c) elseif what == "down" then adDown(c) elseif what == "dealer" then sell(c, dealerPrice(c), "a dealer")
  else local k = tonumber(what:match("^sell(%d)$")); if STEPS[k] then advertise(c, k) end end
end)
vh.on("docs_ask", function()
  if not mine() then return end
  local list = {}
  for _, c in ipairs(my.cars) do
    list[#list + 1] = {id = "car-" .. c.id, name = "Purchase contract: " .. name(c), group = "Vehicles", sub = daysLeft(c), tone = "good", items = {{kind = "card", picture = c.model, text = name(c), sub = "Bought to be sold", fields = {{"Paid", money(c.paid)}, {"Repairs", money(c.spent)}, {"State", math.floor(c.state * 100) .. " %"}, {"To be sold", daysLeft(c)}}},
      {kind = "text", text = faultText(c) or "Bought as seen. No fault was named."}}}
  end
  vh.emit("docs", {from = ID, list = list})
end)

-- ---------------------------------------------------------------------------------------------------- in the menu
page:section("In the paper today")
page:info("On your phone: Browser, Used cars. Or here, by number.")
local pick, slot, step = 1, 1, 2
page:choice("Ad", {"1", "2", "3", "4"}, pick, function(i) pick = i end)
page:status("The ad says", function() local a = my and my.ads[pick] return a and name(a) .. ", " .. (a.gone and "sold" or money(a.price)) .. ", " .. stateWord(a.state) or "-" end)
page:status("The seller writes", function() local a = my and my.ads[pick] return a and a.note or "-" end)
page:action("Go and look at it", function() if mine() then view(my.ads[pick]) end end)
page:help("Car and seller wait by a road 200 to 600 m from here. Of five checks you have time for two.")
page:action("Call it off", function() if yard.busy() then yard.stop("called off") else say("nothing to call off") end end)
page:section("Your cars")
page:choice("Car", {"1", "2"}, slot, function(i) slot = i end)
page:status("That one", function() local c = my and my.cars[slot] return c and name(c) .. ", " .. stateWord(c.state) .. ", " .. daysLeft(c) or "none" end)
page:status("What it cost you", function() local c = my and my.cars[slot] return c and money(c.paid + c.spent) or "-" end)
page:status("To put it right", function() local c = my and my.cars[slot] return c and (c.work and "in the workshop" or fixCost(c) <= 10 and "nothing to do" or money(fixCost(c))) or "-" end)
page:status("A dealer pays", function() local c = my and my.cars[slot] return c and money(dealerPrice(c)) or "-" end)
page:status("What it went through", function() local c = my and my.cars[slot] return c and (past(c) or "nothing that counts") or "-" end)
page:help("Needs Car care: crashes and missed services since you bought it bring the price down, a car well looked after brings a little more.")
local function own(fn) return function() local c = mine() and my.cars[slot] if c then fn(c) else say("you have no car with that number") end end end
page:status("Where it stands", function() local c = my and my.cars[slot] return c and yard.where(c) or "-" end)
page:action("Wash and polish it", own(function(c) local why = yard.wash(c) if why then say(why) end end))
page:help("By hand, beside the car, three times ten seconds. A clean car brings a little more, and people fall in love with it.")
page:action("Have an expert look at it", own(lookOver))
page:help("$150. Finds everything that is wrong.")
page:action("Put it right", own(fix))
page:help("The dents and every fault you know of. Two minutes.")
page:choice("Price in your ad", {"Low", "Fair", "High"}, step, function(i) step = i end)
page:action("Put an ad in the paper", own(function(c) advertise(c, step) end))
page:action("Let a dealer take it", own(function(c) sell(c, dealerPrice(c), "a dealer") end))
page:help("60 % of what it is worth, at once. After three days this happens by itself.")
page:section("So far")
page:status("Your name in town", function() return my and folk.line() or "-" end)
page:status("Deals and profit", function() return my and my.deals .. ", " .. (my.profit < 0 and "-" or "") .. money(math.abs(my.profit)) or "-" end)
cfg = page:settings({
  {id = "people", label = "Sellers and buyers in person", section = "Settings", default = true, help = "In testing. Needs experimental spawning. Off, or when nobody can come: the talk is the same, at the marker, and the seller drives the car round the block for you."},
  {id = "after", label = "Buyers come back to you", default = true, help = "In testing. Some buy again and expect a price for it. Who finds a fault you hid complains a day or two later. Off: nobody comes back, and what is open waits."},
  {id = "stolen", label = "Some cars are stolen", default = true, help = "The papers show it. The police fetch such a car sooner or later, and it goes on your record."},
})
