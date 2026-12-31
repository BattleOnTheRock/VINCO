-- Small businesses: a shop of your own that earns by the game's clock. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on.
-- In testing.
--   opening     anywhere on foot, up to three. The game has no shop there: it is a marker, a till and a stock kept by this mod.
--   income      each full hour of the clock while it is open and has goods; a good name (Street life, event "reputation") brings
--               up to a third more. The hours you sleep count, a jump of more than a day does not.
--   weather     nobody washes a car in the rain, and a stand in the open sells less; bars and clubs fill up
--   the till    collected on the spot through the game's own pay-in (vh.cash_add, $5,000 at a time), or by a manager
--   robberies   the fuller the till, the likelier. Nobody is spawned: be there in time and the till is saved
--   away.lua    a storm shuts the shops, and a robbery while you cannot come is told afterwards
--   the goods        delivered for the full price, or fetched by you at half: drive to a dealer nearby (a real shop with Map
--                    markers on) and back
--   bigger           each business can grow twice: more income, a bigger till, more goods on the shelves
--   prices, staff, people    more.lua: what there is to decide, an event a day, the keeper, customers and robbers you can see
--   the stall        stall.lua: a table on the pavement with a permit from the town hall, haggling and an inspector
--   large sums       purse.lua: a shop bought while Economy's money balance is on is six times as large (four times with Strict) and paid from the account
-- Events: "docs" (a trade licence each, for the phone's Documents), "places" for Map markers, "guide_to", "day_line" for the morning report, "event_running" while a robbery is on.

local ID = "business"
-- id, name, price, dollars an hour, opens, closes, how many hours a full stock lasts, price of a full stock, the till holds
local KINDS = {
  {id = "food", name = "Food stand", price = 2500, hour = 22, from = 9, to = 21, lasts = 36, stock = 180, till = 900},
  {id = "kiosk", name = "Kiosk", price = 5000, hour = 34, from = 6, to = 23, lasts = 50, stock = 420, till = 1600},
  {id = "wash", name = "Car wash", price = 9000, hour = 60, from = 8, to = 20, lasts = 60, stock = 700, till = 2500},
  {id = "bar", name = "Bar", price = 14000, hour = 105, from = 18, to = 4, lasts = 40, stock = 1100, till = 4000},
  {id = "club", name = "Night club", price = 20000, hour = 170, from = 21, to = 5, lasts = 32, stock = 1500, till = 6000},
}
local BY = {}
for _, k in ipairs(KINDS) do BY[k.id] = k end
local MOST, CLOSE = 3, 25
local LEVELS, GROW = 2, 0.6                      -- how often one can grow, and what that costs of its price
local receipts                                    -- receipts.lua: an older save gives the money back, so what it paid for is asked about
local function written(how, ...) if receipts then receipts[how](...) end end
local A                                           -- away.lua: a storm, and a robbery you cannot come to
local M, P                                       -- more.lua and purse.lua; without them the shops are as they always were
local function big(s) return 1 + 0.4 * (s.level or 0) end
local function times(s) return s.times or 1 end
local function holds(s) return math.floor(BY[s.kind].till * big(s) * times(s)) end
local function goods(s) return math.floor(BY[s.kind].stock * (1 + 0.25 * (s.level or 0)) * times(s) * (M and M.goods(s) or 1)) end
local CAMERA, MANAGER = 1200, 2500
local T                                           -- stall.lua: a table on the pavement
local S, L, F                                    -- stage.lua, rules.lua (town hall, licences, checks) and folk.lua (troubles, regulars, weeks)
local function minute() return S and S.minute() or nil end
local shops = vh.store.get("shops", {})          -- {kind, name, x, y, z, stock 0..1, till, camera, manager, order (hours left), earned}
local stats = vh.store.get("stats", {earned = 0, saved = 0, robbed = 0})
local cfg, page, build
local kind, pick = 1, 1
local rep, repAt = 50, -99999
local marks, heist = {}, nil                     -- heist: {shop, mark, till, sum}
local lastMinute, rest, today, reported = nil, 0, 0, 0
local waited, waitingAt = false, -1e9            -- "waiting" of Home and sleep: this hour was waited through, in part or all of it; when it was said last
vh.on("waiting", function(_, v) if type(v) == "table" then waitingAt = v.on == true and vh.ticks() or -1e9 if v.on == true then waited = true end end end)
local AWAKE, lost = 12, 0                         -- hours of a jump of the clock that count at most; what the shops took from each other
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local run                                        -- a trip for goods: {shop, x, y, z, name, sum, state = "there" | "back", mark, till}
local dealers, dealersAt, nextFind = {}, -99999, 0

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end
local function save() vh.store.set("shops", shops); vh.store.set("stats", stats) end
local function say(text) vh.notify("Business: " .. text) end
local function wanted() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) > 0 end
local function open(k, hour) if A and A.shut() then return false end if k.from < k.to then return hour >= k.from and hour < k.to end return hour >= k.from or hour < k.to end
local function mission() return vh.has("mission") and vh.mission() == true end
local function notNow() return mission() and "not during a mission" or wanted() and "not while the police are after you" or nil end      -- a no has its reason

vh.on("reputation", function(_, v) if type(v) == "table" then rep, repAt = tonumber(v.value) or 50, vh.ticks() end end)
local function customers() return vh.ticks() - repAt < 12000 and 0.67 + rep / 150 or 1 end    -- 50: as always

local RAIN = {food = 0.6, kiosk = 0.85, wash = 0.15, bar = 1.15, club = 1.1}
local function weather(id) return (tonumber(n("MISC::GET_RAIN_LEVEL")) or 0) > 0.2 and RAIN[id] or 1 end
local function placeMarks()
  for _, m in ipairs(marks) do vh.marker_remove(m) end
  marks = {}
  if not cfg or not cfg.map then return end
  for _, s in ipairs(shops) do
    local m = vh.marker_add({x = s.x, y = s.y, z = s.z}, "friendly")
    if m then
      marks[#marks + 1] = m
      if vh.has("marker_colour") then vh.marker_colour(m, "yellow") end
      if vh.has("marker_name") then vh.marker_name(m, s.name) end
    end
  end
end
local function nearest(most)
  local p = me()
  local here = p and pos(p)
  local best, bestD
  for i, s in ipairs(shops) do
    local d = here and dist(here, s) or 1e9
    if d <= (most or 1e9) and (not bestD or d < bestD) then best, bestD = i, d end
  end
  return best, bestD
end

vh.on("place_found", function(_, v)
  if type(v) == "table" and v["for"] == ID and type(v.list) == "table" then dealers, dealersAt = v.list, vh.ticks() end
end)

-- ---------------------------------------------------------------------------------------------------- what is paid for
local DONE = {}                                   -- kind -> what happens once it is paid (what, ok)
local function byName(name) for i, s in ipairs(shops) do if s.name == name then return s, i end end end
local function whose(w) for i, s in ipairs(shops) do if w.id and s.id == w.id then return s, i end end return byName(w.shop) end      -- a new name while the bank still books
local function mark()                             -- a number of its own for each shop, for what is told to others
  local most = tonumber(vh.store.get("last", 0)) or 0
  for _, s in ipairs(shops) do if type(s.id) ~= "string" then most = most + 1; s.id = "s" .. most; vh.store.set("last", most) end end
end
mark()
-- A sale on its way into the account names the till as a part of the price: until the bank has answered nobody takes from it.
local function selling(s)
  if not (P and P.busy()) then return false end
  local d = vh.store.get("deal", nil)
  return type(d) == "table" and d.kind == "sold" and d.id == s.id
end
local ins = {}                                    -- tills that went into the wallet: {id, shop, sum, part, at}, the last few
local function wentIn(s, sum, part) ins[#ins + 1] = {id = s.id, shop = s.name, sum = sum, part = part, at = vh.ticks()}; if #ins > 6 then table.remove(ins, 1) end end
local function income(s, sum, kind) vh.emit("income", {from = ID, what = kind == "sale" and "sold: " .. s.name or "the till of " .. s.name, sum = math.floor(sum), kind = kind or "shop", t = minute()}) end
local function buy(sum, what)                     -- why not, or nil: paid, or on its way. Only a large shop may use the account
  if P then return P.pay(sum, what) end
  local ok, why = vh.cash_take(sum)
  if not ok then return tostring(why) end
  DONE[what.kind](what, true)
end
function DONE.goods(w, ok)
  local s = whose(w)
  if ok then vh.emit("expense", {from = ID, what = "goods, " .. (s and s.name or w.shop), sum = w.sum or 0, t = minute()}) end
  if not s then return end
  if not ok then s.order = nil; return say("the goods for " .. s.name .. " were not paid") end
  if not w.quiet then written("bought", "goods", w.sum or 0, "Goods, " .. s.name, {shop = s.name, stock = s.stock}) end
  s.order = 3
  save()
  if not w.quiet then say("goods for " .. s.name .. " ordered, $" .. (w.sum or 0) .. ". They come in three hours") end
end
-- ---------------------------------------------------------------------------------------------------- an hour passes
local function deliver(s) s.order, s.stock = nil, 1; say("the goods for " .. s.name .. " are there"); if M then M.delivered(s) end end
-- The manager's round. The game books one payment at a time and refuses the next one for some seconds: tried again each second.
local function managers()
  if mission() then return end                    -- he waits until the mission is over
  for _, s in ipairs(shops) do
    if s.due and not selling(s) then
      s.due = s.due > 1 and s.due - 1 or nil
      local part = s.times and s.till or math.min(s.till, 5882)      -- 85 % of it make the $5,000 of one pay-in, what is left comes after it
      local sum = math.floor(part * 0.85)
      local paid, bank = false, s.times and P
      if s.till > 20 then
        if bank then paid = P.into(sum, {kind = "till", shop = s.name, id = s.id, part = part, account = true, text = "Till of " .. s.name}) == nil else paid = vh.cash_add(sum, "Till of " .. s.name) end
      end
      if paid then
        s.till, s.full, s.earned = s.till - part, nil, (s.earned or 0) + sum
        stats.earned = stats.earned + sum
        if not bank then income(s, sum); wentIn(s, sum, part) end      -- through the bank: income once the account shows it (DONE.till)
        save()
        say(s.name .. "'s manager brings you $" .. sum)
      elseif not s.order and s.stock < 0.25 and not (run and run.shop == s) then      -- and keeps the shelves full
        local sum = math.max(1, math.floor(goods(s) * (1 - s.stock)))
        buy(sum, {kind = "goods", shop = s.name, id = s.id, sum = sum, quiet = true, wallet = not s.times, text = "Goods, " .. s.name})
      end
    end
  end
end
-- Large shops share the customers of one city: of what they take together in an hour, above SHARED only half comes (E: the money
-- balance; a shop from before is not in it). Three large clubs would else earn twice what the best job does, without you.
local SHARED = 3000
local function shared(sum) return sum > SHARED and (SHARED + (sum - SHARED) / 2) / sum or 1 end
local function anHour(hour)
  local sums, large = {}, 0
  for i, s in ipairs(shops) do
    local k = BY[s.kind]
    if s.order then s.order = s.order - 1; if s.order <= 0 then deliver(s) end end
    if open(k, hour) and s.stock > 0 then
      local sum = math.floor(k.hour * big(s) * times(s) * cfg.pay / 100 * customers() * weather(k.id) * (0.7 + math.random() * 0.6) * (M and M.factor(s) or 1) + 0.5)
      if s.camera and math.random(100) > 97 then sum = sum + 20 * times(s) end      -- a caught shoplifter pays
      sums[i] = sum
      if s.times then large = large + sum end
    end
  end
  lost = math.floor(large * (1 - shared(large)) + 0.5)
  for i, s in ipairs(shops) do
    local k, sum = BY[s.kind], sums[i]
    if sum then
      if s.times then sum = math.floor(sum * shared(large) + 0.5) end
      s.stock = math.max(0, s.stock - (M and M.use(s) or 1) / k.lasts)
      if M then sum = M.sold(s, sum) end          -- not every dollar has to arrive
      s.till = math.min(holds(s), s.till + sum)
      today = today + sum
      if s.stock == 0 then say(s.name .. " has run out of goods") end
      if s.till >= holds(s) and not s.full then s.full = true; say("the till of " .. s.name .. " is full") end
    end
    if s.manager and hour == 8 then s.due = 40 end
  end
  if M then M.hour(hour) end
  if F then F.hour(hour) end
  managers()
  save()
end
-- ---------------------------------------------------------------------------------------------------- robberies
local function endHeist(text)
  if not heist then return end
  if heist.mark then vh.marker_remove(heist.mark) end
  heist = nil
  if M then M.heistOver() end
  vh.emit("guide_off", {from = ID})
  save()
  if text then say(text) end
end
local function startHeist(s)
  heist = {shop = s, till = vh.ticks() + cfg.time * 1000, sum = math.floor(s.till * (0.5 + math.random() * 0.4))}
  heist.mark = vh.marker_add({x = s.x, y = s.y, z = s.z}, "objective")
  if heist.mark and vh.has("marker_colour") then vh.marker_colour(heist.mark, "red") end
  vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = ID})
  say(string.format("%s is being robbed! Be there in %d seconds", s.name, cfg.time))
end
local function robbers(hour)                     -- once an hour of the clock
  if heist or cfg.robbers == 0 or mission() or wanted() or A and A.shut() then return end
  local where = A and cfg.away ~= false and A.where()
  for _, s in ipairs(shops) do
    local full = s.till / holds(s)
    if s.till >= 200 and math.random() * 100 < cfg.robbers / 24 * full * (s.camera and 0.4 or 1) * ((hour >= 21 or hour < 5) and 1.5 or 1) then
      if where then return A.raid(s, where) end
      return startHeist(s)
    end
  end
end
local function saved(text)
  stats.saved = stats.saved + 1
  vh.emit("deed", {points = 2})
  endHeist(text)
end
local function robbed(sum, text)                 -- a robbery that ended in a talk (more.lua)
  local s = heist and heist.shop
  if not s then return end
  s.till, s.full = s.till - math.min(sum, s.till), nil
  stats.robbed = stats.robbed + 1
  endHeist(text)
end
local function tickHeist(now)
  local s, p = heist.shop, me()
  local d = p and not n("ENTITY::IS_ENTITY_DEAD", p) and dist(pos(p), s) or 1e9
  if M and now < heist.till + 30000 and M.robbery(heist, d) then return end      -- somebody stands there: it is settled with words
  if d < CLOSE then return saved("the robbers saw you coming and ran. The till is safe") end
  if now < heist.till then return end
  local sum = math.min(heist.sum, s.till)
  s.till, s.full = s.till - sum, nil
  stats.robbed = stats.robbed + 1
  endHeist("$" .. sum .. " are gone from the till of " .. s.name .. (s.camera and "" or ". A camera makes it rarer"))
end

-- ---------------------------------------------------------------------------------------------------- goods fetched by you
local function sendOn(s, sum, hours)             -- goods you have paid at the dealer and could not bring: they come by van, nothing is lost
  s.order = s.order or hours
  save()
  say("the dealer sends the goods for " .. s.name .. ", you have paid $" .. sum .. " for them. They come in " .. hours .. " hours")
end
local function endRun(text, keep)                -- keep: in how many hours what is paid for comes all the same; without it, it is gone
  if not run then return end
  if run.mark then vh.marker_remove(run.mark) end
  local s, sum = run.shop, run.sum
  run = nil
  vh.store.set("fetching", nil)
  if keep and sum and s.stock < 0.95 then sendOn(s, sum, keep) end
  vh.emit("guide_off", {from = ID .. " goods"})
  if text then say(text) end
end
local function leadRun(at, name, colour)
  if run.mark then vh.marker_remove(run.mark) end
  run.mark = vh.marker_add({x = at.x, y = at.y, z = at.z}, "objective")
  if run.mark and vh.has("marker_colour") then vh.marker_colour(run.mark, colour) end
  vh.emit("guide_to", {name = name, x = at.x, y = at.y, z = at.z, from = ID .. " goods"})
end
-- The game knows the roads near you only, on an island perhaps only one (2026-12-25 in Key Lento: none 300 m away in 16 directions): so nearer and
-- nearer, and at the end whichever road is at least 90 m off
local function dealerRoad(at)
  for try = 1, 32 do
    local a = math.random() * 2 * math.pi
    local far = try <= 8 and 400 + math.random() * 400 or try <= 20 and 220 + math.random() * 160 or 120 + math.random() * 100
    local road = vh.road_near({x = at.x + math.cos(a) * far, y = at.y + math.sin(a) * far, z = at.z}, try > 20 and 150 or nil)
    if road and dist(road, at) > (try <= 20 and 200 or 90) and dist(road, at) < 1200 then return road end
  end
end
local function fetch()
  local s = shops[pick]
  if not s then return say("you have none yet") end
  if run then return say("you are fetching goods already") end
  if s.order then return say("the goods are on their way already") end
  if s.stock > 0.95 then return say("the shelves are full") end
  if notNow() then return say(notNow()) end
  if not vh.has("road_near") then return say("this needs a newer menu") end
  local at, spot, name = pos(me()), nil, "the dealer"
  if vh.ticks() - dealersAt < 60000 then
    local good = {}
    for _, d in ipairs(dealers) do
      local road = vh.road_near({x = d.x, y = d.y, z = at.z}, 70)
      if road and math.sqrt((road.x - d.x) ^ 2 + (road.y - d.y) ^ 2) < 70 and dist(road, s) > 150 then good[#good + 1] = {road, d.name} end
    end
    if #good > 0 then local g = good[math.random(#good)]; spot, name = g[1], g[2] end
  end
  spot = spot or dealerRoad(at)
  if not spot then return say("no dealer around here") end
  run = {shop = s, x = spot.x, y = spot.y, z = spot.z, name = name, state = "there", till = vh.ticks() + 900000}
  leadRun(run, name, "yellow")
  say("goods for " .. s.name .. " at " .. name .. ". Come by car, you have 15 minutes")
end
local function tickRun(now)
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then return endRun("the trip is off", 3) end
  if now > run.till then return endRun(run.sum and "too late, the goods are spoiled" or "the dealer has gone") end
  if mission() then return endRun("another time, you are busy", 3) end
  if A and A.where() == "cell" then return endRun("the trip is off", 3) end      -- taken in on the way: what is paid for comes by van
  local at, car = pos(p), n("PED::GET_VEHICLE_PED_IS_USING", p, false)
  if car == 0 then car = nil end
  if run.state == "there" then
    if dist(at, run) > 14 then run.told = nil; return end
    if not car then if not run.told then run.told = true; say("they load it into a car, come with one") end return end
    if wanted() then if not run.told then run.told = true; say("not with the police behind you") end return end
    if n("ENTITY::GET_ENTITY_SPEED", car) > 1 then return end
    local s = run.shop
    local sum = math.max(1, math.floor(goods(s) * (1 - s.stock) * 0.5))
    local ok, why = vh.cash_take(sum, "Goods, " .. s.name)
    if not ok then return endRun("not bought: " .. tostring(why)) end
    vh.emit("expense", {from = ID, what = "goods, " .. s.name, sum = sum, t = minute()})
    vh.store.set("fetching", {id = s.id, sum = sum})      -- paid: a crash or a load on the way back does not lose them
    written("bought", "goods", sum, "Goods, " .. s.name, {shop = s.name, stock = s.stock})
    run.state, run.sum, run.car = "back", sum, car
    leadRun(s, s.name, "green")
    say("loaded, $" .. sum .. ". Bring it to " .. s.name .. " in this car")
  else
    if not n("ENTITY::DOES_ENTITY_EXIST", run.car) then return endRun("the car is gone", 3) end      -- the game took it away, or it burnt out: what is paid for comes by van, as after a crash
    if dist(at, run.shop) > CLOSE or car ~= run.car or n("ENTITY::GET_ENTITY_SPEED", car) > 1 then return end
    run.shop.stock = 1
    save()
    endRun("the shelves of " .. run.shop.name .. " are full again")
  end
end

local nextTick, nextTell = 0, 0
vh.on_frame(function()
  local now = vh.ticks()
  if now < nextTick then return end
  nextTick = now + 1000
  if vh.paused() then return end                  -- the world stands: nothing is counted, nobody is sent home
  if #shops == 0 or not cfg then
    lastMinute = nil
    if P then P.tick(now) end                     -- the first one may be on its way out of the account
    if L then L.state(now) end
    return
  end
  if M then M.tick(now) end
  if L then L.tick(now) end
  if A then A.tick() end
  if T then T.tick(now) end
  if run then tickRun(now) end
  if now >= nextFind then nextFind = now + 25000; vh.emit("place_find", {["for"] = ID, kinds = {"shop", "food"}, from = 250, to = 900}) end
  if heist then
    if now >= nextTell then nextTell = now + 3000; vh.emit("event_running", {id = ID}) end
    tickHeist(now)
  end
  managers()
  -- The minute with its day (stage.lua). The hour alone cannot tell a clock set back by three hours from one that went on by 21:
  -- a mission that sets its own time filled every till with up to twelve hours.
  local minute = S and S.minute() or n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
  local passed = lastMinute and minute - lastMinute or 0
  if not S then passed = passed % 1440; if passed > 1430 then passed = 0 end
  elseif passed < 0 or passed >= 1440 then          -- set back, or a day and more at once: that counts for nothing
    if passed < -10 or passed >= 1440 then vh.log(string.format("business: the clock jumped by %d minutes, no income for that", passed)) end
    passed = 0
  end
  lastMinute = minute
  rest = rest + passed
  if rest < 60 then return end
  local hours = rest // 60
  rest = rest % 60
  -- Hours slept or skipped count only as far as you were awake before: twelve at most. Else a week in bed fills every till.
  local awake = clamp(tonumber(stats.awake) or AWAKE, 0, AWAKE)
  -- An hour waited through comes alone, but it is one of those: it uses up what you were awake and brings nothing new.
  local lived = hours == 1 and not waited
  waited = vh.ticks() - waitingAt < 2500
  local counted = lived and 1 or math.min(hours, awake)
  stats.awake = lived and math.min(AWAKE, awake + 1) or awake - counted
  if counted < hours then vh.log(string.format("business: %d hours at once, %d of them count", hours, counted)) end
  for i = counted - 1, 0, -1 do anHour((minute // 60 - i) % 24) end
  if lived then robbers(minute // 60) end         -- not while you sleep or wait
end)

-- ---------------------------------------------------------------------------------------------------- what you do
local function here() return n("PED::IS_PED_ON_FOOT", me()) and pos(me()) end
-- Shop units of your own (the agency of Home and sleep, "estate_places"): a business there costs a fifth less to open, for the room is
-- yours, and the page of the unit names it ("estate_guests"). Without that part nothing is different.
local units, unitsSaid = {}, ""
local function unitAt(at) for _, u in ipairs(units) do if (u.x - at.x) ^ 2 + (u.y - at.y) ^ 2 <= u.r * u.r then return u end end end
local function tellUnits(again)
  if #units == 0 and unitsSaid == "" and not again then return end
  local list, sign = {}, ""
  for _, s in ipairs(shops) do local u = unitAt(s) if u then list[#list + 1] = {place = u.id, name = s.name, x = s.x, y = s.y} sign = sign .. tostring(u.id) .. s.name end end
  if again or sign ~= unitsSaid then unitsSaid = sign vh.emit("estate_guests", {from = ID, list = list}) end
end
vh.on("estate_places", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  units = {}
  for _, e in ipairs(v.list) do if type(e) == "table" and e.kind == "shop" and tonumber(e.x) and tonumber(e.y) then units[#units + 1] = {id = e.id, x = e.x, y = e.y, r = tonumber(e.r) or 30} end end
  tellUnits(true)
end)
vh.every(5000, function() tellUnits() end)
vh.after(4000, function() vh.emit("estate_places_ask", {}) end)
local function openOne()
  local k = KINDS[kind]
  if #shops >= MOST then return say("three are the most you can look after") end
  if notNow() then return say(notNow()) end
  local at = here()
  if not at then return say("get out of the car first") end
  for _, s in ipairs(shops) do if dist(at, s) < 60 then return say(s.name .. " is too close") end end
  local by = M and M.times() or 1
  local why = buy(math.floor(k.price * by * (unitAt(at) and 0.8 or 1)), {kind = "open", shop = k.id, x = at.x, y = at.y, z = at.z, times = by > 1 and by or nil, wallet = by == 1, untaxed = by > 1, text = "A new shop: " .. k.name})
  if why then return say("not opened: " .. why) end
end
function DONE.open(w, ok)
  local k = BY[w.shop]
  if not ok then return say("your new shop was not paid, the bank did not book it") end
  vh.emit("expense", {from = ID, what = "a new shop: " .. k.name, sum = w.sum or k.price * (w.times or 1), kind = "invest", free = w.untaxed or nil, t = minute()})
  local name, count = k.name, 1
  local function taken() for _, s in ipairs(shops) do if s.name == name then return true end end end
  while taken() do count = count + 1; name = k.name .. " " .. count end
  shops[#shops + 1] = {kind = k.id, name = name, x = w.x, y = w.y, z = w.z, stock = 0.5, till = 0, earned = 0, times = w.times}
  mark()
  if L then L.opened(shops[#shops]) end
  written("bought", "shop", w.sum or k.price * (w.times or 1), name, {shop = name}, "shop-" .. name)
  pick = #shops
  save(); placeMarks(); build()
  vh.emit("mail", {from = ID, sender = "Trade office", subject = "your trade licence", text = L and L.letter(shops[#shops]) or "Your new business may open its doors. The licence is in your Documents.", app = "phone.docs", path = "d:" .. ID .. "|" .. name})
  if L then L.tell() end
  say(string.format("%s is yours. Open from %02d:00 to %02d:00, half a stock is in", name, k.from, k.to))
end
local function chosen() local s = shops[pick]; if not s then say("you have none yet") end return s end
local function collect()
  local i = nearest(CLOSE)
  if not i then return say("stand at one of your businesses") end
  local s = shops[i]
  local sum = math.min(5000, s.till)
  if sum < 1 then return say("the till of " .. s.name .. " is empty") end
  if selling(s) then return say(s.name .. " is being sold, the till goes with it") end
  local ok, why = vh.cash_add(sum, "Till of " .. s.name)
  if not ok then return say("not paid out: " .. tostring(why)) end
  s.till, s.full, s.earned = s.till - sum, nil, (s.earned or 0) + sum
  stats.earned = stats.earned + sum
  income(s, sum)
  wentIn(s, sum)
  save()
  say("$" .. sum .. " from the till of " .. s.name)
end
local function order()
  local s = chosen()
  if not s then return end
  if s.order then return say("the goods are on their way, " .. s.order .. " hours") end
  if s.stock > 0.95 then return say("the shelves are full") end
  if run and run.shop == s then return say("you are fetching them yourself") end
  local sum = math.max(1, math.floor(goods(s) * (1 - s.stock)))
  local why = buy(sum, {kind = "goods", shop = s.name, id = s.id, sum = sum, wallet = not s.times, text = "Goods, " .. s.name})
  if why then return say("not ordered: " .. why) end
end
local function add(what, price, text)
  local s = chosen()
  if not s then return end
  if s[what] then return say(s.name .. " has that already") end
  local why = buy(price * times(s), {kind = "add", shop = s.name, id = s.id, what = what, said = text, text = what:gsub("^%l", string.upper) .. ", " .. s.name, sum = price * times(s), wallet = not s.times})
  if why then return say("not paid: " .. why) end
end
function DONE.add(w, ok)
  local s = whose(w)
  if not s then return end
  if not ok then return say("the bank did not book it") end
  s[w.what] = true
  written("bought", "add", w.sum or 0, w.what:gsub("^%l", string.upper) .. ", " .. s.name, {shop = s.name, what = w.what})
  vh.emit("expense", {from = ID, what = w.what .. ", " .. s.name, sum = w.sum or 0, kind = "invest", t = minute()})
  save()
  say(w.said or w.text)                           -- text: from a payment that was on its way when 0.7 ended
end
local function growPrice(s) return math.floor(BY[s.kind].price * GROW * (1 + (s.level or 0)) * times(s)) end
local function enlarge()
  local s = chosen()
  if not s then return end
  if (s.level or 0) >= LEVELS then return say(s.name .. " is as big as it gets") end
  local why = buy(growPrice(s), {kind = "grow", shop = s.name, id = s.id, sum = growPrice(s), wallet = not s.times, text = "A larger shop, " .. s.name})
  if why then return say("not paid: " .. why) end
end
function DONE.grow(w, ok)
  local s = whose(w)
  if not s then return end
  if not ok then return say("the bank did not book it") end
  vh.emit("expense", {from = ID, what = "a larger shop, " .. s.name, sum = w.sum or growPrice(s), kind = "invest", t = minute()})
  s.level, s.full = (s.level or 0) + 1, nil
  written("bought", "grow", w.sum or 0, "A larger shop, " .. s.name, {shop = s.name})
  save()
  say(s.name .. " is bigger now, " .. math.floor(big(s) * 100 + .5) .. " % of the start")
end
local function worth(s) return math.floor(BY[s.kind].price * 0.5 * times(s) * (1 + GROW * (s.level or 0) * ((s.level or 0) + 1) / 2)) end      -- without the till
-- What a sale pays: half of what was put in, the till, and what the police still hold for the shop after a robbery (s.back: it would be
-- lost with the shop). More than a wallet takes at once goes into the account (purse.lua); with the setting "A sale pays all a shop is
-- worth" off a small shop brings $5,000 at most, as before 1.1.
local function price(s)
  local all = worth(s) + s.till + (s.back and math.floor(tonumber(s.back.sum) or 0) or 0)
  return P and (s.times or cfg.whole ~= false) and all or math.min(5000, all)
end
local asked                                       -- {id, sum, till}: "Sell it" was pressed once: the second press within 10 s sells
local function sell()
  local s = chosen()
  if not s then return end
  if heist and heist.shop == s then return say("not while it is being robbed") end
  local sum = price(s)
  if not (asked and asked.id == s.id and asked.sum == sum and vh.ticks() <= asked.till) then      -- one press sold a shop for good: it asks first, and names the sum that is booked
    asked = {id = s.id, sum = sum, till = vh.ticks() + 10000}
    return say("sell " .. s.name .. " for $" .. sum .. "? Press Sell it again within ten seconds")
  end
  asked = nil
  if run and run.shop == s then endRun(nil, 3) end      -- the sale may still fail: then the goods come by van
  local what = {kind = "sold", shop = s.name, id = s.id, sum = sum, account = s.times ~= nil, text = "Sold: " .. s.name}
  local ok, why
  if P then why = P.into(sum, what) else ok, why = vh.cash_add(sum, what.text); why = not ok and tostring(why) or nil end
  if why then return say("not sold: " .. why) end
  if not P then DONE.sold(what, true) end
end
function DONE.sold(w, ok)
  local s, i = whose(w)
  if not s then return end
  if not ok then return say(s.name .. " is not sold, the money never came") end
  income(s, w.sum, "sale")
  table.remove(shops, i)
  if L then L.gone(s) end
  local was = {}
  for k, v in pairs(s) do was[k] = v end
  written("sold", "sold", w.sum, s.name, {shop = was}, "shop-" .. s.name)
  pick = math.max(1, math.min(pick, #shops))
  save(); placeMarks(); build()
  say(s.name .. " is sold for $" .. w.sum)
end
function DONE.till(w, ok)                        -- the till, brought to the bank
  local s = whose(w)
  local sum = tonumber(w.sum) or 0
  if ok then return income(s or {name = tostring(w.shop)}, sum) end      -- income only when the account shows it: else tax was due on money that never came
  if not s then return end
  s.till, s.earned = s.till + (tonumber(w.part) or sum), math.max(0, (s.earned or 0) - sum)      -- part: a manager's share was taken off as well
  stats.earned = math.max(0, stats.earned - sum)
  save(); say("the bank did not book the money of " .. s.name .. ", it is in the till again")
end

-- The game took a pay-in back afterwards (the account book says "did not go through"): that money is in the till again.
vh.on("ledger_new", function(_, v)
  if type(v) ~= "table" or v.mod ~= ID or v.why ~= "did not go through" then return end
  local sum = tonumber(v.sum) or 0
  for i = #ins, 1, -1 do
    local w = ins[i]
    if vh.ticks() - w.at > 60000 then table.remove(ins, i)      -- the game says so within seconds, or never
    elseif sum < 0 and -sum == w.sum then table.remove(ins, i); return DONE.till(w, false) end
  end
end)

vh.on("places_ask", function()
  if #shops == 0 then return end
  local list = {}
  for _, s in ipairs(shops) do list[#list + 1] = {name = s.name .. (s.till > 0 and ", $" .. s.till or ""), x = s.x, y = s.y, z = s.z} end
  vh.emit("places", {from = "Businesses", list = list})
end)
vh.on("day_ask", function(_, v)                   -- the morning report of Home and sleep; peek: only a look at it
  if #shops == 0 then return end
  local till, low = 0, 0
  for _, s in ipairs(shops) do till = till + s.till; if s.stock < 0.2 and not s.order then low = low + 1 end end
  if type(v) == "table" and v.peek then
    return vh.emit("day_line", {from = "Business", text = "$" .. till .. " to collect" .. (low > 0 and ", " .. low .. " need goods" or "")})
  end
  vh.emit("day_line", {from = "Business", text = string.format("$%d made, $%d in the tills%s", today - reported, till, low > 0 and ", " .. low .. " need goods" or "")})
  reported = today
end)
vh.on("player_spawned", function() lastMinute = nil end)
vh.on_stop(function() endHeist(); endRun(nil, 3); for _, m in ipairs(marks) do vh.marker_remove(m) end; marks = {}; if L then L.stop() end; if T then T.stop() end; if M then M.stop() end; save() end)

-- ---------------------------------------------------------------------------------------------------- page
page = vh.page("Small businesses")
build = function()
  if M then M.build() end
  local by = M and M.times() or 1
  page:clear()
  page:section("Status")
  for i, s in ipairs(shops) do
    page:status(s.name, function()
      if not shops[i] then return "-" end
      local k = BY[s.kind]
      local coming = s.order and " (coming)" or run and run.shop == s and " (you)" or ""
      if A and A.shut() then return string.format("shut, a storm, goods %d %%%s, till $%d of $%d", math.floor(s.stock * 100 + .5), coming, s.till, holds(s)) end
      local w = weather(k.id)
      return string.format("%s%s, goods %d %%%s, till $%d of $%d", open(k, n("CLOCK::GET_CLOCK_HOURS")) and "open" or "closed", w < 1 and ", quiet: it rains" or w > 1 and ", busy: it rains" or "", math.floor(s.stock * 100 + .5),
        coming, s.till, holds(s))
    end)
  end
  page:status("Earned in all", function() return "$" .. stats.earned end)
  if M then page:status("Customers", function() return lost > 0 and "your shops share them: $" .. lost .. " less in the last hour" or "enough for all your shops" end) end
  page:status("Robberies stopped / lost", function() return stats.saved .. " / " .. stats.robbed end)
  page:action("Collect the till here", collect)
  page:help("Stand at the business. At most $5,000 at a time.")
  page:section("Open a new one")
  local names = {}
  for i, k in ipairs(KINDS) do names[i] = string.format("%s ($%d)", k.name, k.price * by) end
  page:choice("Kind", names, kind, function(i) kind = i end)
  page:status("Income a day, about", function() local k = KINDS[kind]; return "$" .. k.hour * by * ((k.to - k.from) % 24) end)
  page:status("Opening hours", function() local k = KINDS[kind]; return string.format("%02d:00 to %02d:00", k.from, k.to) end)
  page:status("Full shelves", function() local k = KINDS[kind]; return "$" .. k.stock * by .. " for " .. k.lasts .. " hours" end)
  page:action("Open it where I stand", openOne)
  page:help("On foot, up to three, 60 m apart. There is no shop to walk into: a marker on the map, a till and a stock.")
  page:info("Hours you sleep or skip count only as far as you were awake before, twelve at most.")
  if M and by > 1 then page:info("Large shops share the customers of the city: above $3,000 an hour for all of them together only half comes.") end
  if M then
    page:action("Prices, staff and today", function() vh.open_page("Prices and staff") end)
    page:help("What each of your shops costs its customers, who works there, and what happens there today.")
  end
  if T and cfg.stall ~= false then T.build(page) end
  if #shops > 0 then
    page:section("Look after it")
    names = {}
    for i, s in ipairs(shops) do names[i] = s.name end
    page:choice("Business", names, pick, function(i) pick = i end)
    page:action("Order goods", order)
    page:help("You pay what is missing on the shelves. Three hours of the clock later it is there. No goods, no income.")
    page:action("Fetch the goods myself, half price", fetch)
    page:help("Drive to a dealer nearby and bring the goods back in the same car, within 15 minutes.")
    page:action("Stop fetching", function() endRun("the trip is off", 12) end)
    page:help("Goods you have paid for already come by van then, in twelve hours.")
    page:status("To make it bigger", function() local s = shops[pick]; return not s and "-" or (s.level or 0) >= LEVELS and "as big as it gets" or "$" .. growPrice(s) end)
    page:action("Make it bigger", enlarge)
    page:help("Twice at most. Each time 40 % more income and a bigger till, but also a quarter more goods to pay.")
    if M and shops[pick] and shops[pick].times then
      page:info(string.format("A shop from the time of the money balance: everything is %d times as large. A manager costs $%d, a camera $%d.", shops[pick].times, MANAGER * shops[pick].times, CAMERA * shops[pick].times))
    end
    page:action("Hire a manager ($" .. MANAGER .. ")", function() add("manager", MANAGER, "a manager collects each morning at eight, keeps 15 % and orders goods when they run low") end)
    page:action("Put up a camera ($" .. CAMERA .. ")", function() add("camera", CAMERA, "robbers think twice now") end)
    page:action("Give it a name", function()
      local s = chosen()
      if s then vh.ask_text("Name", s.name, function(t)
        if not t or t == "" then return end
        local was, new = s.name, t:sub(1, 24)
        for _, o in ipairs(shops) do if o ~= s and o.name == new then return say("another shop of yours has that name") end end
        s.name = new
        for _, e in ipairs(receipts and receipts.list or {}) do      -- they know it by its name
          if e.data.shop == was then e.data.shop, e.key = s.name, e.key and "shop-" .. s.name end
        end
        save(); placeMarks(); build()
        if L then L.tell() end
      end) end
    end)
    page:action("Lead me there", function() local s = chosen(); if s then vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = ID}); say("needs Map markers for the arrow") end end)
    page:action("Sell it", sell)
    page:help(shops[pick] and shops[pick].times and "Half of what you put in, and the till. The money goes into your account." or cfg.whole == false and "Half of what you put in and the till, at most $5,000." or "Half of what you put in, and the till. More than $5,000 go into your account.")
  end
  local list = {
    {id = "pay", label = "Income", section = "Settings", min = 25, max = 300, step = 25, default = 100, unit = "%"},
    {id = "robbers", label = "Robberies, chance a day", min = 0, max = 40, step = 5, default = 10, unit = "%", help = "With a full till; a camera makes it less than half. Never while you sleep, are wanted or in a mission."},
    {id = "time", label = "Time to get there", min = 60, max = 600, step = 30, default = 180, unit = "s"},
    {id = "map", label = "Show them on the map", default = true},
    {id = "whole", label = "A sale pays all a shop is worth", default = true, help = "What a wallet does not take at once goes into your account. Off: a small shop brings $5,000 at most, as it was before."},
    {id = "daily", label = "Something happens each day", default = true, help = "The health office, a burst pipe, an old customer: two answers, on the page Prices and staff and in Contacts."},
    {id = "people", label = "People in the shop", default = true, help = "In testing. Somebody behind the counter, up to two customers, and robbers you can talk to. Needs experimental spawning."},
    {id = "folk", label = "Staff and customers with troubles", default = true, help = "In testing. A clerk wants a rise, is ill or takes from the till, a customer complains, regulars have a name, and a bad week is felt."},
    {id = "rules", label = "Town hall, licences and checks", default = true, help = "In testing. A new shop has to be registered, a bar needs a licence for alcohol, and now and then somebody looks at the till or the kitchen. First a letter with days to do it, then a fine. No shop is ever closed for good."},
    {id = "rivals", label = "Rivals and protection money", default = false, help = "In testing. Somebody opens the same shop next door, and in bad streets two men want money every week."},
    {id = "storm", label = "Shut in a storm", default = true, help = "In testing. While a storm of Storm season is over the city nobody sells, nobody buys and nobody robs. Afterwards they open again."},
    {id = "away", label = "No alarm when you cannot come", default = true, help = "In testing. In a cell, in hospital or at work you hear of a robbery afterwards, from whoever works there, and less is gone."},
    {id = "stall", label = "Street stall", default = true, help = "In testing. A table on the pavement with a permit from the town hall: people stop and name a price. Off: no stall on this page and in Contacts."},
  }
  cfg = page:settings(list, function(id) if id == "stall" and T then if cfg.stall ~= false then T.close() end vh.after(100, build) end if id == "map" then placeMarks() elseif id == "rules" and L then L.tell() elseif id == "whole" then vh.after(100, build) end end)
  page:section("Keys")
  page:key("collect", "Collect the till here", nil, collect)
end
local text, common, purse
if vh.read_file then text, common, purse = vh.read_file("more.lua"), vh.read_file("stage.lua"), vh.read_file("purse.lua") end
if text and common and purse then
  cfg = {pay = 100, robbers = 10, time = 180, map = true, whole = true, daily = true, people = true, folk = true, rules = true, storm = true, away = true}      -- until the page has them
  P = load(purse, "=purse")()(vh, ID, DONE, minute)
  S = load(common, "=stage")()(vh, ID)
  local function there(d) return byName(d.shop) ~= nil end
  local function changed(s) s.full = nil; save(); build() end
  receipts = load(vh.read_file("receipts.lua"), "=receipts")()(vh, ID, S, {
    shop = {has = there, undo = function(d)
      local s, i = byName(d.shop)
      if not s then return end
      if heist and heist.shop == s then endHeist() end
      if run and run.shop == s then endRun() end
      table.remove(shops, i)
      pick = math.max(1, math.min(pick, #shops))
      placeMarks()
      changed(s)
    end},
    add = {has = function(d) local s = byName(d.shop) return s and s[d.what] or false end, undo = function(d) local s = byName(d.shop) if s then s[d.what] = nil; changed(s) end end},
    grow = {has = function(d) local s = byName(d.shop) return s and (s.level or 0) > 0 or false end, undo = function(d) local s = byName(d.shop) if s then s.level = math.max(0, (s.level or 0) - 1); changed(s) end end},
    goods = {has = there, undo = function(d)
      local s = byName(d.shop)
      if not s then return end
      if run and run.shop == s then endRun() end
      s.order, s.stock = nil, math.min(s.stock, tonumber(d.stock) or 0)
      changed(s)
    end},
    sold = {undo = function(d)
      if #shops >= MOST or type(d.shop) ~= "table" or not BY[d.shop.kind] or byName(d.shop.name) then return false end
      shops[#shops + 1] = d.shop
      placeMarks()
      changed(d.shop)
    end},
  })
  local E = {bill = load(vh.read_file("billed.lua"), "=billed")()(vh), shops = shops, BY = BY, CLOSE = CLOSE, say = say, save = save, big = big, holds = holds, goods = goods, open = open, nearest = nearest, collect = collect,
    saved = saved, robbed = robbed, cfg = function() return cfg end, heist = function() return heist end, run = function() return run end, rebuild = function() build() end,
    fetch = function(i) local was = pick; pick = i; fetch(); pick = was end, brand = function() return vh.store.get("brand", nil) end, setBrand = function(t) vh.store.set("brand", t) end,
    stats = function() return stats end, mark = mark, buy = buy, DONE = DONE, whose = whose, worth = worth, selling = selling, wentIn = wentIn}
  M = load(text, "=more")()(vh, S, P, E)
  E.M = M
  local rules, folk = vh.read_file("rules.lua"), vh.read_file("folk.lua")
  if rules then L = load(rules, "=rules")()(vh, S, P, E, M); E.L = L end
  if folk then F = load(folk, "=folk")()(vh, S, P, E, M); E.F = F end
  local far = vh.read_file("away.lua")
  E.endHeist = endHeist
  if far then A = load(far, "=away")()(vh, S, E); E.A = A end
  local street, post = vh.read_file("stall.lua"), vh.read_file("letters.lua")
  if street and post then T = load(street, "=stall")()(vh, S, E, load(post, "=letters")()(vh, ID, S)); E.T = T end
end
do                                                -- goods you had paid at a dealer when the game or the mod ended
  local f = vh.store.get("fetching", nil)
  local s = type(f) == "table" and whose({id = f.id})
  if f ~= nil then vh.store.set("fetching", nil) end
  if s and s.stock < 0.95 then s.order = s.order or 3; save(); vh.log("business: goods for " .. s.name .. " were paid, they come by van") end
end
build()
placeMarks()
-- The next goal on "Money at a glance" (Economy): the kind you have chosen on the page.
vh.on("money_goal_ask", function()
  local by = M and M.times() or 1
  if #shops < MOST then vh.emit("money_goal", {from = ID, text = "A business: " .. KINDS[kind].name, sum = KINDS[kind].price * by}) end
end)
-- In the phone's Contacts (Phone apps): each of your shops.
vh.on("contacts_ask", function()
  local list = {}
  for i, s in ipairs(shops) do
    if i <= 12 then
      list[i] = {id = s.name, name = s.name, sub = string.format("$%d in the till, shelves %d %% full", s.till // 1, s.stock * 100 // 1), acts = {
        {act = "order", text = "Order goods", right = "$" .. math.max(1, math.floor(goods(s) * (1 - s.stock))), confirm = "Order goods for $" .. math.max(1, math.floor(goods(s) * (1 - s.stock))) .. "?",
         why = s.order and "They are on their way" or s.stock > 0.95 and "The shelves are full" or nil},
        {act = "way", text = "Lead me there"}}}
      local e = M and M.event(s)
      if e then                                   -- today's event: two answers
        list[i].sub = string.format(e.text, s.name)
        table.insert(list[i].acts, 1, {act = "event a", text = e.a, right = "$" .. math.floor(M.price(s)), confirm = list[i].sub .. ". " .. e.a .. " for $" .. math.floor(M.price(s)) .. "?"})
        table.insert(list[i].acts, 2, {act = "event b", text = e.b, confirm = list[i].sub .. ". " .. e.b .. "?"})
      end
      if L then L.acts(s, list[i].acts) end
    end
  end
  if L then L.contacts(list) end
  if F then F.contacts(list) end
  if T and cfg.stall ~= false then T.contacts(list) end
  if #list > 0 then vh.emit("contacts", {from = ID, list = list}) end
end)
-- In the phone's Documents: a trade licence for each of them.
vh.on("docs_ask", function()
  local list = {}
  for i, s in ipairs(shops) do
    local k = BY[s.kind]
    if k then
      local hours = string.format("%02d:00 to %02d:00", k.from, k.to)
      local items = {
        {kind = "card", text = "Trade licence", sub = s.name, right = L and not L.registered(s) and "not registered yet" or "valid", tone = L and not L.registered(s) and "warn" or "good", fields = {{"Owner", "You"}, {"Number", string.format("T-%s%02d", k.id:sub(1, 2):upper(), i)}, {"Trade", k.name}, {"Opening hours", hours},
          {"Paid for it", "$" .. k.price * times(s)}, {"Size", math.floor(big(s) * 100 + .5) .. " %"}, {"The till holds", "$" .. holds(s)}, {"Earned so far", "$" .. (s.earned or 0) // 1}}},
        {kind = "text", text = "It earns each hour it is open and has goods. Without goods there is no income."},
        {kind = "text", text = s.manager and "Your manager brings you the till each morning at eight, keeps 15 %, and orders goods when they run low." or "Nobody collects for you: fetch the till yourself, $5,000 at a time. A full till takes no more."},
        {kind = "text", text = (s.camera and "It has a camera: robbers are rarer." or "There is no camera. The fuller the till, the likelier a robbery.") .. " There is no insurance for the till."},
        {kind = "text", text = "Sold, it brings half of what you put in, and the till."},
        {text = "Lead me there", act = "way"}}
      if L then L.papers(s, items) end
      if s.staff then table.insert(items, 3, {kind = "text", text = s.staff.name .. " works here for $" .. s.staff.wage .. " a day, paid out of the till each evening."}) end
      list[#list + 1] = {id = s.name, group = "Work", name = "Licence: " .. s.name, sub = k.name .. ": " .. hours, tone = "good", items = items}
    end
  end
  vh.emit("docs", {from = ID, list = list})
end)
vh.on("doc_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  for _, s in ipairs(shops) do
    if s.name == v.id and not (L and L.act(s, v.act)) then vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = ID}) end
  end
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if T and T.call(v.id, v.act) or L and L.call(v.id, v.act) or F and F.call(v.id, v.act) then return end
  for i, s in ipairs(shops) do
    if s.name == v.id and not (L and L.act(s, v.act)) then
      local was = pick                            -- the page keeps the one it shows
      pick = i
      if v.act == "order" then order() elseif M and (v.act == "event a" or v.act == "event b") then M.answer(s, v.act == "event a") elseif v.act == "way" then vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z, from = ID}) end
      pick = was
      return
    end
  end
end)
