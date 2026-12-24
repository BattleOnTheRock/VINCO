-- Test of Home and sleep (docs/mod-tests.md): buying, furnishing, rent, the safe and every kind of night. Where you stand, the
-- clock, your health and the dark screen are stand-ins: you are not moved, and the game's day does not change.
local COORDS, LIFE, GOTO = "ENTITY::GET_ENTITY_COORDS", "ENTITY::SET_ENTITY_HEALTH", "ENTITY::SET_ENTITY_COORDS"
local LIST, cfg, bed = T.need("LIST"), T.need("cfg"), T.need("bed")
local HOMES = {table.unpack(LIST, 1, 4)}                     -- the first four; most cases know only these
local GAUZE, PAINKILLERS = 0xA059B91C, 0x3ADCAB33
local FAR = {x = 20000.0, y = 20000.0, z = 5.0}
local w = {}                                                 -- at, minute (of the month), wanted, car, ms, rain, inside, health, dark, went (where you were put), people
local names = {}                                             -- the names given to the next spots

local function marks() T.need("placeMarks")() end
local function owned() return T.need("owned") end
local function clock() return string.format("%02d:%02d", w.minute % 1440 // 60, w.minute % 60) end
local function stand(h, by) w.at = {x = h.x + (by or 0), y = h.y, z = h.z} end
local function fakes()                                       -- the functions of vh: once more after a restart of the part
  T.fakeVh("dim", function(a) w.dark = a end)
  T.fakeVh("mission", function() return w.mission or false end)
  T.fakeVh("nearby_people", function() return w.people or {} end)
  T.fakeVh("doors_near", function(x, y, z, r)                 -- made-up doors; the real ones are left alone
    local list = {}
    for _, d in ipairs(w.doors or {}) do
      local away = math.sqrt((d.x - x) ^ 2 + (d.y - y) ^ 2 + (d.z - z) ^ 2)
      if away <= r then list[#list + 1] = {id = d.id, x = d.x, y = d.y, z = d.z, far = away, open = 0, locked = d.locked, lockable = d.lockable} end
    end
    table.sort(list, function(a, b) return a.far < b.far end)
    return list
  end)
  T.fakeVh("door_lock", function(id, on) w.asked = (w.asked or 0) + 1 for _, d in ipairs(w.doors or {}) do if d.id == id then d.locked = on and true or w.stuck or false end end return true, "asked" end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("ask_text", function(_, first, fn) fn(names[1] and table.remove(names, 1) or first) end)
end
local function start(all)                                    -- no home, noon of the tenth, far away from everything; all: the whole catalogue
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  w = {at = {x = FAR.x, y = FAR.y, z = FAR.z}, minute = 10 * 1440 + 12 * 60, wanted = 0, ms = 0, rain = 0, inside = 0, health = 200, dark = 0}
  names = {}
  T.fake(COORDS, function() return w.at end)
  T.fake(GOTO, function(_, to) w.went = to end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.minute % 1440 // 60 end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", function() return w.minute % 60 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.minute // 1440 end)
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(h, m) w.minute = w.minute + h * 60 + m end)
  T.fake("CLOCK::SET_CLOCK_TIME", function(h, m) w.minute = w.minute // 1440 * 1440 + h * 60 + m end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car and ped or nil end)
  T.fake("PED::IS_PED_ON_FOOT", function() return not w.car end)
  T.fake("PED::IS_PED_IN_COMBAT", function() return w.fight or false end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.ms end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return w.inside end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return w.rain end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return w.dead or false end)
  T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  T.fake("ENTITY::GET_ENTITY_HEALTH", function() return w.health end)
  T.fake(LIFE, function(_, v) w.health = v end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) w.held = on if on then w.holds = (w.holds or 0) + 1 end end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", function() return not w.noGround end)
  T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", function() end)
  T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() w.wanted = 0 end)
  T.fake("_UNNAMED::_0xA0567FFC02A30D36", function() return w.phone or -1 end)
  fakes()
  if not all then
    T.keep(LIST)
    for i = #LIST, 5, -1 do LIST[i] = nil end
  end
  T.toggle("Prices move", false)
  T.toggle("People at my homes", false)                     -- nobody comes by chance
  T.toggle("Hidden faults and upkeep", false) T.toggle("Other buyers and forced sales", false)      -- the cases of 0.10 switch them on
  local function empty()
    T.set("deal", false, "=estate") T.set("late", nil, "=estate") T.set("quiet", 0, "=estate") T.set("stars", false, "=estate") T.need("E", "=estate").seeing = nil
    for _, t in ipairs({"loans", "sale", "fav", "works", "open", "counted"}) do t = T.need(t, "=estate") for k in pairs(t) do t[k] = nil end end
    for _, t in ipairs({"owned", "spots", "extras", "used", "paid", "doors", "empty"}) do t = T.need(t) for k in pairs(t) do t[k] = nil end end
    T.set("safe", 0) T.set("rentDay", w.minute // 1440) T.set("awake", 0) T.set("told", false) T.set("lastMinute", nil) T.set("shown", {})
  end
  empty()
  T.later(function() empty() T.set("rentDay", -1) marks() end)
  T.purse(100000)
  marks()
  T.set("nextTick", 0) T.wait(450)                           -- once round everything that looks
end
local function buy(i) stand(HOMES[i]) T.press("Buy the home I am standing at") T.wait(100) end
local function quick()                                       -- the dark screen and the pauses of a night take a fifth of their time
  local wait = T.need("_ENV").vh.wait
  T.fakeVh("wait", function(ms) return wait(ms // 5) end)
end
local function luck(v, percent)                              -- math.random(): v, math.random(100): percent, anything else its lowest
  local was = math.random
  math.random = function(a, b) if not a then return v elseif a == 100 and not b then return percent end return b and a or 1 end
  T.later(function() math.random = was end)
end
local function night()                                       -- sleeps now and waits until you are up again -> the event "slept"
  T.mark()
  T.key("Sleep now") T.wait(200)
  if not T.need("busy") then return nil end
  T.till(12000, function() return not T.need("busy") end)
  T.wait(200)
  local _, s = T.sent("slept")
  return s
end

T.case("buying the four homes", function()
  start()
  T.mark() T.press("Buy the home I am standing at")
  T.ok("too far away: it says how far", T.told("the nearest one for sale is") and next(owned()) == nil and T.purse() == 100000, T.notices())
  T.ok("nothing yet", T.says("Your homes") == "0" and T.says("Nearest home of yours") == "none yet", T.says("Nearest home of yours"))
  for i, price in ipairs({2500, 6000, 9000, 14000}) do
    T.purse(100000) T.mark()
    stand(HOMES[i], 20) T.wait(1200)
    T.ok(HOMES[i].name .. ": the price is told as you walk up", T.told("is for sale: $" .. price), T.notices())
    T.press("Buy the home I am standing at")
    T.ok(HOMES[i].name .. " costs $" .. price, T.purse() == 100000 - price and T.says(HOMES[i].name) == "yours", "paid $" .. 100000 - T.purse())
  end
  T.ok("four homes, all sold", T.says("Your homes") == "4" and T.says("Nearest for sale") == "all sold", T.says("Nearest for sale"))
  T.mark() T.press("Buy the home I am standing at")
  T.ok("not twice", T.told("already yours") and T.purse() == 86000, T.notices())
  owned().starlet = nil marks()                              -- the account must keep a dollar
  stand(HOMES[1]) T.purse(2499, 2500) T.mark() T.press("Buy the home I am standing at")
  T.ok("not without the money", T.told("not bought") and T.purse() == 2499 and not owned().starlet, T.notices())
  w.at.z = w.at.z + 40 T.purse(5000) T.press("Buy the home I am standing at")
  T.ok("not from 40 m above it", T.purse() == 5000, "$" .. T.purse())
end)

local function near(a, b) return math.abs(a - b) < .01 end
local function pick(id) for _, h in ipairs(LIST) do if h.id == id then return h end end error("no home " .. id) end
local function item(path, text)                              -- one row of the app
  for _, i in ipairs((T.phone("estate", path))) do if type(i) == "table" and i.text and i.text:find(text, 1, true) then return i end end
end
local function use(path, text) local i = item(path, text) if not i then error("the app has no " .. text .. " on " .. path, 2) end if i.why then return i.why end i.on(1) end
local function settled() T.till(9000, function() return not T.need("deal", "=estate") end) T.wait(100) end
local function noon() w.minute = w.minute + 1440 T.set("rentLived", 1) T.need("rentStep")() end      -- a day that was lived

T.case("the catalogue", function()
  start(true)
  local ids, bad = {}, {}
  for _, h in ipairs(LIST) do
    if ids[h.id] or not (h.price >= 1000 and h.price <= 2000000 and h.size > 10 and h.rooms > 0 and #h.name > 3 and #h.area > 2) then bad[#bad + 1] = h.id end
    ids[h.id] = true
    for _, o in ipairs(LIST) do if o ~= h and math.abs(o.x - h.x) < 5 and math.abs(o.y - h.y) < 5 then bad[#bad + 1] = h.id .. " on " .. o.id end end
  end
  T.ok("every home is whole, and no two at one place", #LIST >= 50 and #bad == 0, #LIST .. " homes; " .. table.concat(bad, ", "))
  T.toggle("Homes for sale on the map", true)
  T.ok("the twelve nearest are on the map", #T.need("marks") == 12, #T.need("marks") .. " markers")
  use("h:peacock", "Remember it")
  T.ok("and one you remembered, however far", #T.need("marks") == 13 and item("fav", "Peacock Villa") ~= nil, #T.need("marks") .. " markers")
end)

T.case("markers only when something changes", function()
  start(true)
  T.toggle("Homes for sale on the map", true)
  owned().starlet = true marks()
  local made, gone = 0, 0
  local vh2 = T.need("_ENV").vh
  local add, remove = vh2.marker_add, vh2.marker_remove
  T.fakeVh("marker_add", function(...) made = made + 1 return add(...) end)
  T.fakeVh("marker_remove", function(...) gone = gone + 1 return remove(...) end)
  local before = #T.need("marks")
  marks() marks()
  T.ok("nothing new: none is made again", made == 0 and gone == 0 and #T.need("marks") == before and before == 13, made .. " made, " .. gone .. " removed")
  owned().bayside = true marks()
  T.ok("one more of yours: its own marker, and those for sale move up", made <= 2 and gone <= 1 and #T.need("marks") == 14, made .. " made, " .. gone .. " removed")
  made, gone = 0, 0 T.emit("player_spawned", {}) T.wait(100)
  T.ok("after a load all of them once more", made == 14 and gone == 14, made .. " made, " .. gone .. " removed")
end)

T.case("the app: finding a home", function()
  start(true)
  local page = T.phone("estate", "")
  T.ok("the start page", page[1].right == tostring(#LIST) and item("", "My homes").right == "0", page[1].right)
  local budget = T.need("find", "=estate") T.keep(budget)
  budget.kind, budget.budget, budget.sort = 5, 1, 2
  page = T.phone("estate", "list")
  T.ok("villas, the cheapest first", page[4].text == "2 homes" and page[5].text == "Fairway Villa" and page[6].text == "Peacock Villa", page[4].text)
  budget.kind, budget.budget = 0, 2
  local all = true
  for i, h in ipairs((T.phone("estate", "list"))) do if i > 4 and tonumber((h.right:gsub("[$,]", ""))) > 10000 then all = false end end
  T.ok("up to $10,000", all, "")
  T.mark() use("h:capri", "Go and see it") T.wait(700)
  local _, to = T.sent("guide_to")
  T.ok("a viewing leads the way", type(to) == "table" and to.name == "Gulf Breeze House" and tostring(T.task("home.estate")):find("Viewing", 1, true) ~= nil, tostring(T.task("home.estate")))
  stand(pick("capri"), 10) T.wait(1500)
  T.ok("there it ends, and the key shows the offer", T.sent("guide_off") == 1 and T.panel() ~= nil, T.notices())
end)

T.case("buying from the account", function()
  start(true)
  local h = pick("capri")
  local known = h.proven                         -- as if nobody had stood there yet: the keys come first
  h.proven = nil T.later(function() h.proven = known end)
  T.purse(500, 158000) T.mark() use("h:capri", "Pay in full") T.wait(300)
  T.ok("not with the last dollar short", not owned().capri and T.need("deal", "=estate") == false, T.notices())
  T.purse(500, 200000) T.mark() use("h:capri", "Pay in full") T.wait(200)
  T.ok("it is yours only when the money has gone", not owned().capri or select(2, T.purse()) == 42000, tostring(owned().capri))
  settled()
  T.ok("$158,000 from the account", owned().capri == true and select(2, T.purse()) == 42000 and T.told("the keys wait at the door"), T.notices())
  local _, tax = T.sent("untaxed")
  T.ok("Economy knows that it was a home", type(tax) == "table" and tax.amount == -158000, type(tax) == "table" and tostring(tax.amount) or "nothing")
  T.mark() T.press("Go home (nearest of mine)") T.wait(400)
  T.ok("nobody is put where the keys have not been taken", w.went == nil and T.told("keys still wait"), T.notices())
  stand(h, 12) T.wait(1200) T.answer("use") T.wait(200)
  local d = T.need("doors").capri
  T.ok("the keys at the door: here you arrive", d ~= nil and near(d.x, h.x + 12), d and tostring(d.x) or "nothing")
  T.toggle("Going home is a taxi ride", false) stand(FAR) T.press("Go home (nearest of mine)") T.wait(3000)
  T.ok("and home it goes", w.went ~= nil and near(w.went.x, h.x + 12), w.went and tostring(w.went.x) or "nowhere")
end)

T.case("at the door", function()
  start(true)
  local h = pick("bigday")
  stand(h, 6) T.purse(3000, 5000) T.wait(1200) T.answer("use") T.wait(200)
  T.answer("full") T.wait(300)
  T.ok("bought at the door from the wallet, with the keys", owned().bigday == true and T.purse() == 800 and T.need("doors").bigday ~= nil, "$" .. T.purse())
  stand(h, 6) T.wait(1200)
  T.press("Kitchen ($1200)") T.purse(2000) T.press("Kitchen ($1200)") T.wait(600) T.mark()
  T.answer("use") T.wait(200) T.answer("eat") T.wait(300)
  T.ok("at home the key opens what it has", T.sent("fed") == 1, T.effects())
  w.car = true T.wait(1000)
  T.ok("no key from the car", T.need("key", "=estate") == nil, "")
end)

T.case("a mortgage", function()
  start(true)
  T.set("econ", nil, "=estate") T.set("econAt", -99999, "=estate")
  T.purse(0, 100000) use("h:capri", "Mortgage over 10 days") settled()
  local loan = T.need("loans", "=estate").capri
  T.ok("a fifth now, the rest in ten days", owned().capri == true and select(2, T.purse()) == 100000 - 31600 and loan and loan.left == 126400 and loan.days == 10, loan and tostring(loan.left) or "no mortgage")
  T.slide("Rent each day", 0) T.set("econAt", -99999, "=estate")
  noon() T.wait(900) settled()
  T.ok("one instalment a day, with interest", loan.left == 126400 - 12640 and loan.open == 0 and select(2, T.purse()) == 68400 - 12640 - math.ceil(126400 * loan.rate), "$" .. select(2, T.purse()))
  stand(pick("capri")) T.mark() T.press("Sell this home")
  T.ok("the quick sale is not for it", owned().capri == true and T.told("mortgage"), T.notices()) stand(FAR)
  T.purse(0, 10) T.mark()
  for i = 1, 4 do T.set("econAt", -99999, "=estate") noon() T.wait(900) end
  T.ok("four missed: warned, still yours", owned().capri == true and loan.missed == 4 and T.sent("mail") >= 4, tostring(loan.missed))
  T.set("econAt", -99999, "=estate") noon() T.wait(900)
  T.ok("the fifth: the bank takes it", not owned().capri and not T.need("loans", "=estate").capri and T.told("has taken"), T.notices())
  T.purse(0, 100000) use("h:capri", "Mortgage over 10 days") settled()
  T.purse(0, 200000) use("my:capri", "Pay it off") settled()
  T.ok("paid off at once", owned().capri == true and not T.need("loans", "=estate").capri and select(2, T.purse()) == 200000 - 126400, "$" .. select(2, T.purse()))
end)

T.case("selling through the agency", function()
  start(true)
  T.purse(0, 200000) use("h:capri", "Pay in full") settled()
  stand(pick("capri")) T.mark() T.press("Sell this home")
  T.ok("a dear home is not sold for $5,000", owned().capri == true and T.told("sell it in the app"), T.notices()) stand(FAR)
  T.slide("Rent each day", 0)
  use("my:capri", "Put it on the market") luck(1, 45) noon()
  local s = T.need("sale", "=estate").capri
  T.ok("an offer at noon", s and s.offer == 158000 and item("", "My homes").sub == "An offer is waiting", s and tostring(s.offer) or "none")
  use("my:capri", "Decline") luck(1, 46) noon()
  T.ok("declined; not every day brings one", s.offer == nil, tostring(s.offer))
  luck(1, 1) noon() T.purse(0, 1000) T.mark() use("my:capri", "Accept") settled()
  T.ok("sold: the price without 3 %", not owned().capri and select(2, T.purse()) == 1000 + 158000 - 4740, "$" .. select(2, T.purse()))
  local _, tax = T.sent("untaxed")
  T.ok("no income for the tax office", type(tax) == "table" and tax.amount == 153260, "")
end)

T.case("a payment that never comes, and one after a restart", function()
  start(true)
  T.purse(0, 200000)
  T.fakeVh("bank_take", function() return true, "asked" end) T.mark()
  use("h:capri", "Pay in full")
  T.till(17000, function() return not T.need("deal", "=estate") end)
  T.ok("nothing booked, nothing bought", not owned().capri and T.told("did not book"), T.notices())
  T.set("deal", {kind = "buy", k = "capri", sum = 158000, price = 158000, from = 358000}, "=estate") T.set("strict", true, "=estate") T.set("till", vh.ticks() + 3000, "=estate")
  T.wait(1000)
  T.ok("after a load the exact amount counts", owned().capri == true, T.notices())
  T.set("deal", {kind = "buy", k = "keysend", sum = 198000, price = 198000, from = 500000}, "=estate") T.set("strict", true, "=estate") T.set("till", vh.ticks() + 1500, "=estate")
  T.wait(2500)
  T.ok("another amount is another save's account", not owned().keysend, T.notices())
end)

T.case("a home that needs work", function()
  start(true)
  local h, works = pick("crosstown"), T.need("works", "=estate")
  T.slide("Rent each day", 2)
  T.ok("sold at 60 %, and it says why", T.phone("estate", "h:crosstown")[1].right == "$38,400" and item("h:crosstown", "Needs work").right == "$64,000", T.phone("estate", "h:crosstown")[1].right)
  stand(h, 3) T.purse(3000, 100000) T.wait(1200) T.answer("use") T.wait(200) T.answer("full") settled()
  T.ok("bought: five jobs wait", owned().crosstown == true and works.crosstown and works.crosstown.done == 0, T.notices())
  local before = w.minute
  use("my:crosstown", "Do it myself") T.till(9000, function() return works.crosstown.done == 1 end) T.wait(300)
  T.ok("three hours and $3,200 for the first", works.crosstown.done == 1 and w.minute - before == 180 and select(2, T.purse()) + T.purse() == 103000 - 38400 - 3200, w.minute - before .. " minutes, $" .. select(2, T.purse()) + T.purse())
  T.ok("the line at the top shows it", tostring(T.task("home.estate")):find("Renovation", 1, true) ~= nil, tostring(T.task("home.estate")))
  stand(FAR) T.purse(0, 50000)
  T.ok("from afar only builders", use("my:crosstown", "Do it myself") ~= nil, "")
  noon() T.ok("no rent from a building site", T.purse() == 0, "$" .. T.purse())
  use("my:crosstown", "Send builders") settled()
  T.ok("they are at it, one job at a time", works.crosstown.hired == true and works.crosstown.done == 1 and use("my:crosstown", "Send builders") ~= nil, tostring(works.crosstown.hired))
  noon()
  T.ok("done at noon", works.crosstown.done == 2 and not works.crosstown.hired, tostring(works.crosstown.done))
  works.crosstown.done = 4 use("my:crosstown", "Send builders") settled() noon()
  local page = T.phone("estate", "my:crosstown")
  T.ok("finished: worth the full price", works.crosstown.done == 5 and page[1].fields[2][2] == "$64,000" and item("my:crosstown", "Next job") == nil, page[1].fields[2][2])
  noon() T.ok("and now it is let", T.purse() > 0, "$" .. T.purse())
end)

T.case("real doors", function()
  start(true)
  local h = pick("capri")
  local function door(id, by, locked, lockable) return {id = id, x = h.x + by, y = h.y, z = h.z, locked = locked, lockable = lockable ~= false} end
  w.doors = {door(1, 3, true), door(2, 9, true), door(3, 5, true, false), door(4, 40, true)}
  stand(h, 5) T.wait(1200)
  T.ok("a home for sale stays locked", w.doors[1].locked and not w.asked, tostring(w.asked))
  T.need("E", "=estate").view(h) T.wait(1800)
  T.ok("open for a viewing: its own doors only", not w.doors[1].locked and not w.doors[2].locked and w.doors[3].locked and w.doors[4].locked, "")
  stand(FAR) T.wait(1800)
  T.ok("locked again behind you", w.doors[1].locked and w.doors[2].locked, "")
  owned().capri = true T.need("doors").capri = {x = h.x + 3, y = h.y, z = h.z}
  stand(h, 5) T.wait(1800)
  T.ok("your own open for you", not w.doors[1].locked and item("my:capri", "Real doors").right == "2", "")
  w.doors[1].locked = true T.wait(1200)
  T.ok("also when a script of the game locks them again", not w.doors[1].locked, "")
  T.toggle("Real doors", false) T.wait(1200)
  T.ok("switched off: as the game has them", w.doors[1].locked and w.doors[2].locked, "")
  T.toggle("Real doors", true) w.stuck = true w.asked = 0
  for _ = 1, 50 do T.set("doorAt", 0, "=estate") T.need("E", "=estate").tick(vh.ticks()) end      -- fifty looks, forty seconds of the game
  T.ok("one that will not open is left alone in the end", w.asked <= 82, w.asked .. " times asked")
  w.stuck = nil T.fakeVh("doors_near", function() return nil end) T.wait(1200)
  T.ok("another build of the game: nothing happens", true, "")
end)

T.case("the game's own list of doors", function()             -- read only, at the place where the test runs
  local p = vh.native(COORDS, vh.native("PLAYER::PLAYER_PED_ID"), true)
  local list = vh.doors_near and vh.doors_near(p.x, p.y, p.z, 100)
  T.game("it can be read", list ~= nil, list and #list .. " doors within 100 m" or "no list")
  for i = 1, math.min(5, list and #list or 0) do
    local d = list[i]
    T.value("door " .. i, string.format("%016X at %.1f %.1f %.1f, %.0f m, locked %s, lockable %s, open %.2f", d.id, d.x, d.y, d.z, d.far, d.locked, d.lockable, d.open))
  end
end)

T.case("stars in your own home", function()
  start(true)
  local h = pick("capri")
  owned().capri = true T.need("doors").capri = {x = h.x, y = h.y, z = h.z}
  stand(h, 4) w.inside = 7 T.wait(900)
  T.mark() w.wanted = 1 T.wait(900)
  T.ok("they go away", w.wanted == 0 and T.told("the police leave"), T.notices())
  w.wanted = 1 T.wait(900)
  T.ok("not twice in a minute", w.wanted == 1, tostring(w.wanted))
  T.set("quiet", 0, "=estate") T.wait(900)
  T.ok("those you bring along stay", w.wanted == 1, tostring(w.wanted))
  w.wanted = 0 w.inside = 0 T.wait(900) w.wanted = 1 T.wait(900)
  T.ok("in front of the house they count", w.wanted == 1, tostring(w.wanted))
  w.wanted = 0 w.inside = 7 w.mission = true T.wait(900) w.wanted = 1 T.wait(900)
  T.ok("and in a mission", w.wanted == 1, tostring(w.wanted))
  w.wanted = 0 w.mission = false T.toggle("My home is private", false) T.wait(900) w.wanted = 1 T.wait(900)
  T.ok("switched off: as the game has it", w.wanted == 1, tostring(w.wanted))
  w.wanted = 0
end)

T.case("prices move", function()
  start(true)
  local market = T.need("market", "=estate") T.keep(market)
  T.toggle("Prices move", true) T.slide("Rent each day", 2)
  for _ = 1, 40 do noon() end
  local low, high = 9, 0
  for _, k in ipairs({"room", "trailer", "house", "flat", "villa"}) do low, high = math.min(low, market[k]), math.max(high, market[k]) end
  T.ok("a little, and never far", low >= .75 and high <= 1.35 and low < high and #market.hist == 30, string.format("%.2f to %.2f", low, high))
  T.ok("the page shows it", T.phone("estate", "market")[1].kind == "chart", "")
  T.toggle("Prices move", false)
  T.ok("switched off: the listed price", T.phone("estate", "h:capri")[1].right == "$158,000", T.phone("estate", "h:capri")[1].right)
end)

T.case("homes on the map", function()
  start()
  T.toggle("Homes for sale on the map", true)
  T.ok("four green markers", #T.need("marks") == 4, #T.need("marks") .. " markers")
  buy(2)
  T.toggle("Homes for sale on the map", false)
  T.ok("only your own", #T.need("marks") == 1, #T.need("marks") .. " markers")
  T.set("nextWorth", 0) T.mark() T.wait(1200)
  local _, h = T.sent("homes")
  T.ok("Economy hears what they are worth", type(h) == "table" and h.value == 6000, type(h) == "table" and tostring(h.value) or "nothing")
  T.mark() T.emit("places_ask", {}) T.wait(200)
  local _, p = T.sent("places")
  T.ok("Map markers gets them all", type(p) == "table" and #p.list == 4 and p.list[1].name == HOMES[2].name and p.list[2].name:find("For sale: ", 1, true) == 1, type(p) == "table" and #p.list .. " places" or "nothing")
  T.mark() T.emit("day_ask", {peek = true}) T.wait(200)
  local _, d = T.sent("day_line")
  T.ok("one line for the overview", type(d) == "table" and d.from == "Homes" and d.text == "1", type(d) == "table" and d.text or "nothing")
end)

T.case("a spot of your own", function()
  start()
  w.car = true T.mark() T.press("Make this spot my home ($5000)")
  T.ok("not from the car", T.told("get out") and T.purse() == 100000, T.notices())
  w.car, w.wanted = false, 1 T.mark() T.press("Make this spot my home ($5000)")
  T.ok("not while wanted", T.told("police") and T.purse() == 100000, T.notices())
  w.wanted = 0
  names = {"Beach hut"}
  T.press("Make this spot my home ($5000)")
  T.ok("$5,000, with the name you typed", T.purse() == 95000 and T.says("Nearest home of yours") == "Beach hut, 0 m", T.says("Nearest home of yours"))
  w.at.x = FAR.x + 40 T.mark() T.press("Make this spot my home ($5000)")
  T.ok("not within 50 m of the last one", T.told("right here already") and T.purse() == 95000, T.notices())
  for i = 2, 5 do w.at.x = FAR.x + i * 100 T.press("Make this spot my home ($5000)") end
  T.ok("five spots", T.says("Your homes") == "5" and T.purse() == 75000, T.says("Your homes") .. ", $" .. T.purse())
  w.at.x = FAR.x + 600 T.mark() T.press("Make this spot my home ($5000)")
  T.ok("five are the most", T.told("sell one first") and T.purse() == 75000, T.notices())
  w.at.x = FAR.x + 500 T.press("Sell this home")
  T.ok("sold for half", T.says("Your homes") == "4" and T.purse() == 77500, "$" .. T.purse() - 75000)
  w.at.x = FAR.x + 1500
  T.ok("the way to the nearest", T.says("Nearest home of yours") == "My place 4, 1.1 km", T.says("Nearest home of yours"))
  T.fakeVh("units", function() return "imperial" end)
  T.ok("in miles", T.says("Nearest home of yours") == "My place 4, 0.7 mi", T.says("Nearest home of yours"))
end)

T.case("furniture and what a home is worth", function()
  start()
  stand(HOMES[1]) T.mark() T.press("Good bed ($800)")
  T.ok("only in a home of yours", T.told("stand at one of your homes") and T.purse() == 100000 and T.says("It has") == "you are not at home", T.notices())
  buy(1) T.purse(10000)
  T.ok("empty at first", T.says("It has") == "nothing yet", T.says("It has"))
  local paid = 0
  for _, e in ipairs({{"Good bed ($800)", 800}, {"Kitchen ($1200)", 1200}, {"Medicine cabinet ($900)", 900}, {"Alarm ($1500)", 1500}, {"Safe ($1000)", 1000}}) do
    T.press(e[1]) paid = paid + e[2]
    T.ok(e[1], T.purse() == 10000 - paid, "paid $" .. 10000 - T.purse())
  end
  T.ok("all five are there", T.says("It has") == "good bed, kitchen, medicine cabinet, alarm, safe", T.says("It has"))
  T.mark() T.press("Kitchen ($1200)")
  T.ok("not a second one", T.told("has that already") and T.purse() == 10000 - paid, T.notices())
  T.set("safe", 300) T.mark() T.press("Sell this home")
  T.ok("the safe must be empty first", T.told("empty the safe first") and owned().starlet == true, T.notices())
  T.set("safe", 0) T.purse(0) T.press("Sell this home")
  T.ok("half its worth: of $2,500 and half of the furniture", T.purse() == (2500 + 5400 // 2) // 2 and not owned().starlet, "$" .. T.purse())
  T.purse(20000) buy(1)
  T.ok("bought again it is empty", T.says("It has") == "nothing yet", T.says("It has"))
  T.purse(20000) buy(4) T.purse(0) T.press("Sell this home")
  T.ok("at most $5,000", T.purse() == 5000, "$" .. T.purse())
  T.mark() stand(FAR) T.press("Sell this home")
  T.ok("only where you stand", T.told("stand at one of your homes") and T.purse() == 5000, T.notices())
end)

T.case("kitchen, cabinet and shower", function()
  start() buy(1)
  T.mark() T.press("Eat at home") T.press("Open the medicine cabinet")
  T.ok("without a kitchen and a cabinet there is nothing", T.told("has no kitchen") and T.told("has no medicine cabinet") and T.sent("fed") == 0, T.notices())
  T.press("Kitchen ($1200)") T.press("Medicine cabinet ($900)") T.mark()
  T.press("Eat at home") T.wait(200)
  local n, f = T.sent("fed")
  T.ok("a meal and a drink for Needs", n == 1 and f.food > .5 and f.drink > .5, n .. " meals")
  T.press("Eat at home") T.wait(200)
  T.ok("once a day", T.sent("fed") == 1 and T.told("all for today"), T.notices())
  local gauze, pills = T.bag(GAUZE), T.bag(PAINKILLERS)
  T.press("Open the medicine cabinet") T.wait(3000)
  T.ok("two Gauze and one pack of Painkillers", T.bag(GAUZE) == gauze + 2 and T.bag(PAINKILLERS) == pills + 1 and T.sent("medicine") == 1, T.bag(GAUZE) .. " and " .. T.bag(PAINKILLERS))
  T.press("Open the medicine cabinet") T.wait(3000)
  T.ok("once a day too", T.bag(GAUZE) == gauze + 2, T.bag(GAUZE) .. "")
  w.minute = w.minute + 1440 T.mark()
  T.press("Eat at home") T.wait(200)
  T.ok("the next day again", T.sent("fed") == 1, T.sent("fed") .. " meals")
  T.mark() T.press("Take a shower") T.wait(1000)
  local dark = w.dark
  T.wait(2000)
  T.ok("a shower: dark, clean, light again", dark == 1 and w.dark == 0 and T.sent("washed") == 1 and T.called("PED::CLEAR_PED_BLOOD_DAMAGE") == 1 and T.called("PED::CLEAR_PED_ENV_DIRT") == 1, T.effects())
  w.wanted = 1 T.mark() T.press("Take a shower") T.wait(300)
  T.ok("not with the police outside", T.told("police") and T.sent("washed") == 0, T.notices())
end)

T.case("the safe", function()
  start() buy(1) T.purse(3000)
  T.slide("Safe: how much at a time", 1000)
  T.mark() T.press("Put money in")
  T.ok("no safe yet", T.told("has no safe") and T.purse() == 3000, T.notices())
  T.press("Safe ($1000)")
  T.press("Put money in")
  T.ok("$1,000 in", T.says("In the safe") == "$1000" and T.purse() == 1000, T.says("In the safe") .. ", wallet $" .. T.purse())
  T.purse(400) T.press("Put money in")
  T.ok("only what you have", T.says("In the safe") == "$1400" and T.purse() == 0, T.says("In the safe"))
  T.mark() T.press("Put money in")
  T.ok("nothing to put in", T.told("nothing to put in"), T.notices())
  T.press("Take money out") T.press("Take money out")
  T.ok("out again", T.says("In the safe") == "$0" and T.purse() == 1400, "wallet $" .. T.purse())
  local n, u = T.sent("untaxed") T.ok("neither spent nor earned: Economy is told", n >= 2 and u.amount == 400, n .. " times")
  T.mark() T.press("Take money out")
  T.ok("the safe is empty", T.told("the safe is empty") and T.purse() == 1400, T.notices())
  T.set("safe", 500) stand(FAR) T.mark() T.press("Take money out")
  T.ok("not from far away", T.told("stand at one of your homes") and T.purse() == 1400, T.notices())
end)

T.case("burglars", function()
  start() buy(1) T.press("Safe ($1000)")
  T.slide("Rent each day", 0)
  T.slide("Burglars, chance a day", 2)
  local function aDay() T.mark() w.minute = w.minute + 1440 T.need("rentStep")() end      -- the mod looks every five seconds: at once
  luck(.5, 2)
  T.set("safe", 1000) aDay()
  T.ok("while you are at home nobody comes", T.need("safe") == 1000, "$" .. T.need("safe"))
  stand(FAR) aDay()
  T.ok("away: 10 to 30 % are gone", T.need("safe") == 800 and T.told("burglars at"), "$" .. T.need("safe") .. " left; " .. T.notices())
  luck(.5, 3) T.set("safe", 1000) aDay()
  T.ok("a chance of 2 %: not every day", T.need("safe") == 1000, "$" .. T.need("safe"))
  luck(.5, 1) T.slide("Burglars, chance a day", 0) aDay()
  T.ok("0 %: never", T.need("safe") == 1000, "$" .. T.need("safe"))
  T.slide("Burglars, chance a day", 20)
  stand(HOMES[1]) T.press("Alarm ($1500)") stand(FAR) aDay()
  T.ok("an alarm keeps them away", T.need("safe") == 1000, "$" .. T.need("safe"))
end)

T.case("a dog at home", function()                            -- the mod Pet dog says "dog_home" {on}
  start() buy(1) T.press("Safe ($1000)") stand(FAR)
  T.slide("Rent each day", 0) T.slide("Burglars, chance a day", 20) T.set("dogAt", -1e9)
  local function aDay() T.mark() T.set("safe", 1000) w.minute = w.minute + 1440 T.need("rentStep")() return T.need("safe") end
  luck(.5, 20)
  T.ok("without it burglars take 20 %", aDay() == 800 and T.says("Your dog") == "does not watch your home", "$" .. T.need("safe"))
  T.emit("dog_home", {on = true}) T.wait(60)
  T.ok("the page says that it watches", T.says("Your dog"):find("watches your home", 1, true) == 1, T.says("Your dog"))
  T.ok("when they come all the same it barks and they take half", aDay() == 900 and T.told("Your dog barked"), "$" .. T.need("safe") .. "; " .. T.notices())
  local come, was = 0, math.random
  local turn = 0                                              -- the first number of a day is the burglars', the second the dog's: 1 to 100 in turn
  math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then turn = turn + 1 return turn % 2 == 1 and 1 or turn // 2 end return b and a or 1 end
  for _ = 1, 100 do if aDay() < 1000 then come = come + 1 end end
  math.random = was
  T.ok("70 % fewer", come == 30, come .. " of 100 nights")
  luck(.5, 20) T.set("dogAt", vh.ticks() - 121000)
  T.ok("nothing heard for two minutes: it does not count", aDay() == 800, "$" .. T.need("safe"))
  T.emit("dog_home", {on = true}) T.wait(60) T.emit("dog_home", {on = false}) T.wait(60)
  T.ok("with you again: at once", aDay() == 800 and w.wanted == 0, "$" .. T.need("safe"))
end)

T.case("rent", function()
  start() buy(1) buy(2) buy(4)
  T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 2)
  T.purse(0) T.set("rentTotal", 0)
  T.set("rentLived", 1) stand(FAR) w.minute = w.minute + 1440 - 60 T.need("rentStep")()    -- 11:00 of the next day
  T.ok("before noon nothing comes", T.purse() == 0, "$" .. T.purse())
  w.minute = w.minute + 60 T.mark() T.wait(5200)
  T.ok("at noon 2 % of $2,500, $6,000 and $14,000", T.purse() == 450 and T.told("the rent came in - $450") and T.says("Rent so far") == "$450", "$" .. T.purse())
  local step = T.need("rentStep") local function look(lived) T.set("rentLived", lived or 1) step() end      -- it looks every five seconds: from here on at once
  look()
  T.ok("once a day", T.purse() == 450, "$" .. T.purse())
  stand(HOMES[4]) w.minute = w.minute + 1440 look()
  T.ok("the home you are at pays nothing", T.purse() == 450 + 170, "$" .. T.purse())
  stand(FAR) w.minute = w.minute + 1440 look(0) T.ok("a day slept away: no rent", T.purse() == 620, "$" .. T.purse())
  w.minute = w.minute + 1440 look(.5) T.ok("twenty minutes of play: half of it", T.purse() == 845, "$" .. T.purse()) T.purse(620)
  T.slide("Rent each day", 0) stand(FAR) w.minute = w.minute + 1440 look()
  T.ok("0 %: no rent", T.purse() == 620, "$" .. T.purse())
end)

T.case("going home", function()
  start()
  T.mark() T.press("Go home (nearest of mine)") T.wait(300)
  T.ok("no home yet", T.told("no home yet") and w.went == nil, T.notices())
  buy(1) T.purse(1000)
  stand(HOMES[1], 12000)
  T.toggle("Going home is a taxi ride", false)
  local before = w.minute
  T.press("Go home (nearest of mine)") T.wait(500)
  local dark = w.dark
  T.wait(2500)
  T.ok("free and at once: dark, at the door, light again", dark == 1 and w.dark == 0 and w.went ~= nil and math.abs(w.went.x - HOMES[1].x) < .01 and T.purse() == 1000 and w.minute == before, "paid $" .. 1000 - T.purse())
  T.toggle("Going home is a taxi ride", true)
  T.press("Go home (nearest of mine)") T.wait(3000)
  T.ok("a taxi for 12 km: $120 and some time", T.purse() == 880 and w.minute > before, "paid $" .. 1000 - T.purse() .. ", " .. w.minute - before .. " minutes")
  stand(HOMES[1], 30000) T.purse(1000) T.press("Go home (nearest of mine)") T.wait(3000)
  T.ok("at most $200", T.purse() == 800, "paid $" .. 1000 - T.purse())
  stand(HOMES[1], 150) T.purse(1000) T.press("Go home (nearest of mine)") T.wait(3000)
  T.ok("150 m: at least $5", T.purse() == 995, "paid $" .. 1000 - T.purse())
  stand(HOMES[1], 30000)
  T.purse(10) w.went = nil T.mark() T.press("Go home (nearest of mine)") T.wait(500)
  T.ok("no money, no taxi", T.told("no taxi") and w.went == nil, T.notices())
  T.purse(1000) w.phone = 1 T.mark() T.press("Go home (nearest of mine)") T.wait(800)
  T.ok("the phone first", T.told("put your phone away") and w.went == nil and T.purse() == 1000, T.notices())
  w.phone, w.holds = -1, 0 T.wait(3500)
  T.ok("then it goes, held until the ground is there", w.went ~= nil and w.holds == 1 and w.held == false, w.holds .. " held")
  w.went = nil w.car = true T.mark() T.press("Go home (nearest of mine)") T.wait(500)
  T.ok("not from the car", T.told("get out") and w.went == nil, T.notices()) w.car = nil
  w.wanted = 2 T.purse(1000) T.mark() T.press("Go home (nearest of mine)") T.wait(500)
  T.ok("not while wanted", T.told("police") and w.went == nil and T.purse() == 1000, T.notices())
end)

T.case("how long you sleep", function()
  start()
  w.minute = 10 * 1440 + 22 * 60 + 30
  for i, at in ipairs({"00:30", "02:30", "06:30", "10:30", "07:00", "20:00"}) do
    T.choose("How long", i)
    T.ok("22:30, " .. T.row("How long", "choice").options[i], T.says("You would wake at") == at, T.says("You would wake at"))
  end
  T.choose("How long", "My own hours") T.slide("My own hours", 9)
  T.ok("my own nine hours", T.says("You would wake at") == "07:30", T.says("You would wake at"))
  w.minute = 10 * 1440 + 6 * 60 + 40 T.choose("How long", "Until 07:00")
  T.ok("06:40 until 07:00 is a whole day", T.need("planned")() == 24 * 60 + 20, T.need("planned")() .. " minutes")
end)

T.case("where you sleep", function()
  start() quick()
  T.choose("How long", "8 hours") T.toggle("Where I sleep matters", true) T.toggle("Morning report", false)
  T.slide("Risk of being woken in the street", 0) T.slide("Risk of being robbed in the street", 0)
  local function at(name, good, set)
    set()
    local told = T.says("You would sleep")
    local from, count = w.minute, T.need("nights")
    local s = night()
    T.ok(name .. ": 8 hours count " .. math.floor(good * 100) .. " %", s ~= nil and math.abs(s.hours - 8 * good) < .01 and w.minute == from + 480 and T.need("nights") == count + 1, told .. (s and ", " .. s.hours .. " good hours" or ", no sleep"))
    T.ok(name .. ": the screen is light again, you know the time", w.dark == 0 and T.told("slept 8 hours") and T.told(clock()), T.notices())
  end
  at("in the street", .6, function() end)
  at("in the rain", .35, function() w.rain = .8 end)
  at("under a roof", .9, function() w.inside = 7 end)
  at("in the car", .75, function() w.car, w.inside = true, 0 end)
  at("at home", 1, function() w.car, w.rain = false, 0 buy(1) end)
  at("in your good bed", 1.25, function() T.press("Good bed ($800)") end)
  T.ok("it reads well", T.told("slept 8 hours in your own good bed"), T.notices())
  T.toggle("Where I sleep matters", false) stand(FAR)
  at("the place does not count", 1, function() end)
  T.mark() T.press("Rest at home") T.wait(300)
  T.ok("Rest at home needs a home", T.told("rest at one of your homes") and not T.need("busy"), T.notices())
  stand(HOMES[1]) T.press("Rest at home") T.wait(100)
  T.ok("there it is the same sleep", T.need("busy") == true, tostring(T.need("busy")))
  T.till(12000, function() return not T.need("busy") end)
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", nil)                    -- should the game not do it
  local from = w.minute % 1440
  night()
  T.ok("the clock moves in any case", w.minute % 1440 == (from + 480) % 1440, clock())
end)

T.case("sleep heals", function()
  start() quick() buy(1)
  T.toggle("Morning report", false) T.toggle("Where I sleep matters", true)
  T.toggle("Heal by the hours slept", false) T.choose("How long", "2 hours")
  w.health = 20 night()
  T.ok("any sleep heals everything", w.health == 200, w.health .. " of 200")
  T.toggle("Heal by the hours slept", true)
  w.health = 20 night()
  T.ok("by the hours: two hours a quarter", w.health == 70, w.health .. " of 200")
  T.choose("How long", "8 hours") w.health = 20 night()
  T.ok("eight good hours everything", w.health == 200, w.health .. " of 200")
end)

T.case("when you can't sleep", function()
  start()
  T.toggle("Morning report", false)
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  for _, c in ipairs({{"wanted", "police", {wanted = 1}}, {"in a mission", "not in a mission", {mission = true}}, {"in a fight", "fighting you", {people = {ped}, fight = true}},
                      {"driving", "stop the vehicle", {car = true, ms = 10}}}) do
    for k, v in pairs(c[3]) do w[k] = v end
    T.mark() T.press("Sleep now") T.wait(300)
    T.ok("not " .. c[1], T.told(c[2]) and not T.need("busy") and T.sent("slept") == 0, T.notices())
    w.wanted, w.mission, w.people, w.fight, w.car, w.ms = 0, nil, nil, nil, nil, 0
  end
  w.dead = true T.press("Sleep now") T.wait(300)
  T.ok("not when dead", not T.need("busy"), tostring(T.need("busy")))
end)

T.case("a rough night in the street", function()
  start() quick() T.purse(1000)
  T.toggle("Morning report", false) T.choose("How long", "8 hours") T.toggle("Heal by the hours slept", false)
  T.slide("Risk of being woken in the street", 50) T.slide("Risk of being robbed in the street", 0)
  luck(.5, 50)
  local from = w.minute
  local s = night()
  T.ok("somebody wakes you after half of it", w.minute - from == 240 and T.told("somebody woke you after 4.0 hours") and s ~= nil and s.place == "street", w.minute - from .. " minutes; " .. T.notices())
  T.ok("nobody robs you at 0 %", T.purse() == 1000, "$" .. T.purse())
  T.slide("Risk of being woken in the street", 0) T.slide("Risk of being robbed in the street", 50)
  night()
  T.ok("robbed: $20 to $120", T.purse() == 980 and T.told("went through your pockets"), T.notices()) T.ok("and it is no shopping", T.sent("expense") == 1 and select(2, T.sent("expense")).kind == "lost" and select(2, T.sent("untaxed")).amount == -20, T.sent("expense"))
  luck(.5, 51) night()
  T.ok("half the nights nobody comes", T.purse() == 980, "$" .. T.purse())
  luck(.5, 1) T.slide("Risk of being woken in the street", 50)
  w.car = true from = w.minute night()
  T.ok("in the car you are safe", T.purse() == 980 and w.minute - from == 480, "$" .. T.purse())
end)

T.case("up too long", function()
  start() quick()
  T.toggle("Morning report", false) T.toggle("Tell me when I have been up too long", true)
  local function pass(minutes) for _ = 1, minutes // 20 do w.minute = w.minute + 20 T.wait(4100) end end
  T.set("awake", 17 * 60 + 35) T.wait(4100) T.mark() pass(20)
  T.ok("under 18 hours: no word", T.notices() == "" and T.says("Awake for") == "17 hours", T.says("Awake for"))
  pass(20)
  T.ok("18 hours: time to sleep", T.told("you have been up for 18 hours"), T.notices())
  T.mark() pass(20)
  T.ok("said once", T.notices() == "", T.notices())
  stand(HOMES[1]) buy(1) T.choose("How long", "8 hours") night()
  T.ok("a good night puts it right", T.says("Awake for") == "0 hours", T.says("Awake for"))
  T.toggle("Tell me when I have been up too long", false)
  T.wait(4100) T.set("awake", 17 * 60 + 55) T.mark() pass(20)
  T.ok("switched off: no word", T.need("awake") >= 18 * 60 and T.notices() == "", T.notices())
end)

T.case("the morning report", function()
  start() quick() buy(1)
  T.toggle("Morning report", true) T.choose("How long", "8 hours")
  T.set("rentTotal", 300) T.set("rentBefore", 180)
  local id = vh.on("day_ask", function(_, v) if not (type(v) == "table" and v.peek) then vh.emit("day_line", {from = "Money", text = "open bills $42"}) end end)
  T.later(function() vh.off(id) end)
  night()
  T.till(3000, function() return T.told("Money") end)
  T.ok("the others' lines and your rent", T.told("Money: open bills $42") and T.told("rent since last time $120"), T.notices())
  T.ok("the page keeps it", T.says("Money") == "open bills $42" and T.says("Body") == "-", T.says("Homes"))
  T.toggle("Morning report", false)
  night() T.wait(2000)
  T.ok("switched off: no report", not T.told("Good morning"), T.notices())   -- the page of Better Life may ask as well
end)

T.case("on the phone and in the browser", function()
  start()
  local function heard(ask, answer) T.mark() T.emit(ask, {}) T.wait(200) local n, v = T.sent(answer) return n, v end
  T.ok("no home, nobody to call", heard("contacts_ask", "contacts") == 0, "")
  T.toggle("Going home is a taxi ride", true) buy(1)
  local n, c = heard("contacts_ask", "contacts") T.ok("a taxi home", n == 1 and c.list[1].name == "Taxi home" and c.list[1].acts[1].right == "$1 per 100 m", n .. " times")
  T.ok("it asks first, with the fare", tostring(c.list[1].acts[1].confirm):find("$1 per 100 m, at least $5 and at most $200", 1, true) ~= nil, tostring(c.list[1].acts[1].confirm))
  stand(HOMES[1], 12000) T.purse(1000)
  T.emit("contact_call", {from = "friends", act = "home"}) T.wait(300) T.ok("another number is not ours", T.purse() == 1000 and not w.went, "$" .. T.purse())
  T.emit("contact_call", {from = "home", id = "taxi", act = "home"}) T.wait(300) T.ok("you are on the way", select(2, heard("contacts_ask", "contacts")).list[1].acts[1].why == "You are on the way", "")
  T.emit("contact_call", {from = "home", id = "taxi", act = "home"}) T.wait(3000) T.ok("one ride: $120, at your door", T.purse() == 880 and w.went and math.abs(w.went.x - HOMES[1].x) < .01 and w.dark == 0, "paid $" .. 1000 - T.purse())
  w.wanted, w.went = 1, nil T.mark() T.emit("contact_call", {from = "home", id = "taxi", act = "home"}) T.wait(300) T.ok("not while wanted", T.told("police") and not w.went and T.purse() == 880, T.notices()) w.wanted = 0
  T.toggle("Going home is a taxi ride", false) n, c = heard("contacts_ask", "contacts") T.ok("without a fare it is free, and nothing to ask", c.list[1].acts[1].right == "free" and c.list[1].acts[1].confirm == nil, tostring(c.list[1].acts[1].confirm))
  local site
  n, site = heard("web_ask", "web_site")
  T.ok("the homes for sale", n == 1 and #site.items == 4 and site.items[2].act ~= HOMES[1].id and site.items[2].right:find("$", 1, true) == 1, n .. " sites")
  T.mark() T.emit("web_do", {from = "home", act = HOMES[2].id}) T.wait(200) local _, to = T.sent("guide_to")
  T.ok("the way to one, nothing is bought", type(to) == "table" and to.name == HOMES[2].name and to.x == HOMES[2].x and not owned()[HOMES[2].id] and T.purse() == 880, T.notices())
end)

-- ---- 0.9.0: tenants, neighbours, a burglar at the door, guests, furniture, three ideas
local Q = T.need("people")
local function days(k, count) for _ = 1, count do w.minute = w.minute + 1440 T.set("rentLived", 1) T.need("rentStep")() end end
local function clockworks()                                  -- the calendar beside the day of the month; nobody made or asked for by chance
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 0)
  T.fake("ENTITY::GET_ENTITY_HEADING", 0) T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", nil)
  T.toggle("Key at the door", false) T.toggle("People at my homes", true)
  T.set("visit", {k = "nobody", at = 1e12}, "=people")
  for _, t in ipairs({"tenants", "street", "rooms", "offers"}) do t = T.need(t, "=people") for k in pairs(t) do t[k] = nil end end
  T.later(function() Q.strike() Q.door = nil for _, t in ipairs({"tenants", "street", "rooms", "offers"}) do t = T.need(t, "=people") for k in pairs(t) do t[k] = nil end end end)
end

T.case("ten days with a tenant", function()
  start() clockworks() buy(4) T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 2) stand(HOMES[4])
  local k = HOMES[4].id
  T.press("Find a tenant for this home") T.wait(200)
  local q = T.panel()
  T.ok("three ask for it, each with other references", q and #Q.applicants(k) == 3, q and q.title or "no panel")
  local refs = {} for _, a in ipairs(Q.applicants(k)) do refs[a.rely] = a end
  T.ok("whoever is a risk offers more", refs[1] and refs[2] and refs[3] and refs[1].ask - refs[1].income * 12 - refs[1].noise * 6 > refs[3].ask - refs[3].income * 12 - refs[3].noise * 6, "")
  T.answer("1") T.wait(200)
  T.ok("one has the keys", T.need("tenants", "=people")[k] ~= nil and T.says("Lives here"):find("paid up", 1, true) ~= nil, T.says("Lives here"))
  T.shot("tenant")
  stand(FAR)
  local base, got = Q.base(HOMES[4]), {}
  local real = math.random
  for rely = 1, 3 do                                          -- ten days each, the dice at 5, 15, ... 95
    local t = T.need("tenants", "=people") t[k] = {name = "Test Tenant", job = "a nurse", income = 2, noise = 1, rely = rely, ask = 100, owed = 0, days = 0}
    T.purse(0)
    for d = 1, 10 do
      math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then return d * 10 - 5 end return b and a or 1 end
      if t[k] then t[k].broken = nil end days(k, 1)
      T.purse(math.min(T.purse(), 15000))
    end
    math.random = real
    got[rely] = {sum = T.purse() + (t[k] and t[k].owed or 0), paid = t[k] and t[k].paid or 0, owed = t[k] and t[k].owed or 0}
    T.value("references " .. rely .. ": days paid of ten", got[rely].paid)
    T.value("references " .. rely .. ": open after ten days, $", got[rely].owed)
  end
  T.ok("good ones pay ten of ten, bad ones five", got[3].paid == 10 and got[2].paid == 8 and got[1].paid == 5, got[1].paid .. ", " .. got[2].paid .. ", " .. got[3].paid)
  T.ok("no dollar is lost or made: paid and open are ten rents", got[1].sum == base * 10 and got[2].sum == base * 10 and got[3].sum == base * 10, base * 10 .. ": " .. got[1].sum .. ", " .. got[2].sum .. ", " .. got[3].sum)
end)

T.case("a repair, a reminder, notice and the court", function()
  start() clockworks() buy(4) T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 2) stand(FAR)
  local k, t = HOMES[4].id, T.need("tenants", "=people")
  t[k] = {name = "Test Tenant", job = "a nurse", income = 2, noise = 1, rely = 1, ask = 100, owed = 0, days = 0}
  local base = Q.base(HOMES[4])
  luck(.5, 5) T.mark() days(k, 1)
  T.ok("something breaks, you get a letter", type(t[k].broken) == "table" and T.told("is broken") and T.sent("mail") >= 1, T.notices())
  T.purse(1000) T.emit("contacts_ask", {}) T.wait(200)
  local _, c = T.sent("contacts")
  T.ok("the tenant is on your phone", c and c.list[2] and c.list[2].id == k and c.list[2].acts[2].act == "repair", c and tostring(#c.list))
  T.emit("contact_call", {from = "home", id = k, act = "repair"}) T.wait(200)
  T.ok("repaired and paid", not t[k].broken and T.purse() < 1000, "$" .. T.purse())
  luck(.5, 99) days(k, 2)
  T.ok("two rents are open", t[k].owed == 2 * base, "$" .. t[k].owed)
  T.purse(1000) T.mark() Q.remind(k) T.ok("asked in vain", T.told("more time") and T.purse() == 1000, T.notices())
  T.mark() Q.court(k)
  T.ok("the court: $250, a date in two days", T.purse() == 750 and t[k].court == T.need("S", "=people").day() + 2 and T.sent("date_add") == 1, "$" .. T.purse())
  days(k, 2)
  T.ok("out, with half of the debt", t[k] == nil and T.told("is out"), T.notices())
  t[k] = {name = "Test Tenant", job = "a nurse", income = 2, noise = 1, rely = 3, ask = 100, owed = 0, days = 0}
  luck(.5, 50) Q.notice(k) days(k, 2) local still = t[k] ~= nil days(k, 1)
  T.ok("notice: gone after three days", still and t[k] == nil, "")
end)

T.case("the neighbours", function()
  start() clockworks() buy(1) stand(HOMES[1])
  local k = HOMES[1].id
  local a, m = Q.neighbour(k, 1) local b = Q.neighbour(k, 2)
  T.ok("two with names, polite at first", a ~= b and a == Q.neighbour(k, 1) and m == 50 and T.says("Next door"):find("polite", 1, true) ~= nil, T.says("Next door"))
  Q.mood(k, 30)
  local lost, who = Q.shout(HOMES[1], 200) T.ok("in a good mood they drive burglars off: half stays", lost == 100 and who == a, lost .. " by " .. tostring(who))
  Q.mood(k, -60) T.ok("in a bad one they look away", Q.shout(HOMES[1], 200) == 200 and Q.risk(HOMES[1]) == 1.5, "x" .. Q.risk(HOMES[1]))
  Q.mood(k, 10) T.need("tenants", "=people")[k] = {name = "Loud Tenant", job = "a student", income = 1, noise = 3, rely = 3, ask = 100, owed = 0, days = 0}
  luck(.5, 50) T.slide("Burglars, chance a day", 0) stand(FAR) T.mark() days(k, 2)
  T.ok("a loud tenant: they complain", T.told("complains about the noise"), T.notices())
  Q.mood(k, 40) T.mark() T.emit("groceries", {where = "home", list = {{id = "eggs", name = "Eggs", n = 1}}}) T.wait(200)
  T.ok("they take your groceries in", T.told("taken your groceries in"), T.notices())
end)

T.case("a burglar at the door while you are near", function()
  start() clockworks() buy(1) T.press("Safe ($1000)") T.set("safe", 1000)
  local s = T.need("S", "=people") local mayCall = s.mayCall s.mayCall = function() return true end T.later(function() s.mayCall = mayCall end)
  local here = vh.native("PLAYER::PLAYER_PED_ID")
  local model = vh.find_model("s_m_x_aa_industrialcleaner_00") or vh.find_model("prop_am_sofa_01a_2s")
  T.value("a look for the burglar", model ~= nil)
  local made, alive = nil, true                              -- the person is a stand-in: nobody is put into the world here
  local person, leave = s.person, s.leave
  s.person = function(o) made = {ped = here, gone = o.gone, o = o} return made end
  s.leave = function(q, why) if q and not q.over then q.over = true q.gone(why or "done", q) end end
  T.set("look", function() return 1 end, "=people")
  T.later(function() s.person, s.leave = person, leave end)
  T.fakeVh("hands_up", function() return true end)
  luck(.5, 1) stand(HOMES[1], 100) T.mark() days("", 1) T.wait(300)
  T.ok("somebody is at your door, nothing is gone yet", made ~= nil and T.told("somebody is at your door") and T.need("safe") == 1000, T.notices())
  T.shot("burglar")
  made.o.on_use(made) T.wait(200)
  T.ok("three things to say", T.panel() and T.panel().kind == "talk", T.panel() and T.panel().text)
  T.answer("photo") T.wait(600)
  T.ok("a picture for the record", T.sent("known_add") == 1 and select(2, T.sent("deed")).seen == "camera" and T.need("safe") == 1000 and Q.door == nil, T.notices())
  T.ok("ten days of peace", Q.risk(HOMES[1]) == 0)
  T.need("street", "=people")[HOMES[1].id].safe = nil
  T.mark() made = nil days("", 1) T.wait(300) s.leave(made, "time")
  T.ok("nobody stops them: 10 to 30 % are gone", T.need("safe") == 800 and T.told("burglars at"), "$" .. T.need("safe"))
  T.emit("dog_home", {on = true}) T.wait(60) T.set("safe", 1000) T.mark() made = nil days("", 1) T.wait(300) local barked = T.told("your dog barks") s.leave(made, "time") T.set("dogAt", -1e9)
  T.ok("with the dog at home it barks, and they take half", barked and T.need("safe") == 900 and w.wanted == 0, "$" .. T.need("safe") .. "; " .. T.notices())
end)

T.case("guests", function()
  start() clockworks() buy(1) stand(HOMES[1]) T.purse(100) T.toggle("People at my homes", false)
  w.minute = 11 * 1440 + 15 * 60 T.mark() T.press("Have guests over ($60)") T.wait(200)
  local _, m = Q.neighbour(HOMES[1].id, 1)
  T.ok("$60, good for the nerves", T.purse() == 40 and T.sent("calm") == 1 and (m == 44 or m == 45), "$" .. T.purse() .. ", neighbours " .. m)
  T.mark() T.press("Have guests over ($60)") T.ok("once a day", T.told("one party a day") and T.purse() == 40, T.notices())
  w.minute = 12 * 1440 + 23 * 60 T.purse(100) T.press("Have guests over ($60)") _, m = Q.neighbour(HOMES[1].id, 1)
  T.ok("late at night the neighbours mind", m >= 28 and m <= 31, "mood " .. m)
end)

T.case("furniture you can see", function()
  start() clockworks() buy(1) stand(HOMES[1]) T.purse(5000)
  T.mark() T.press("Put the furniture where I stand") T.ok("off from the start", T.told("switched off") and T.purse() == 5000, T.notices())
  local whole = true
  for i, s in ipairs(Q.STYLES) do local c = Q.known(i) T.value(s[1] .. ": things this game knows", c) whole = whole and #s[3] >= 5 and #s[3] <= 8 end
  T.ok("three styles, five to eight things each", whole and #Q.STYLES == 3)
  T.toggle("Furniture I can see", true) T.choose("Furniture style", 2)
  local s, stood, struck = T.need("S", "=people"), nil, 0
  local things, strike, model = s.things, s.strike, s.model
  s.model = function(name) return type(name) == "string" and name:find("^prop_") and 7 or model(name) end
  s.things = function(list) stood = list local set = {} for i in ipairs(list) do set[i] = vh.native("PLAYER::PLAYER_PED_ID") end return set end
  s.strike = function(set) if set then struck = struck + 1 end end
  T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", true)
  T.later(function() Q.strike() s.things, s.strike, s.model = things, strike, model end)
  T.press("Put the furniture where I stand") T.wait(2300)
  T.ok("six things stand in front of you, $1,800", stood and #stood == 6 and T.purse() == 3200 and Q.shown() == 6, "$" .. T.purse() .. ", " .. Q.shown())
  local far = 0 for _, o in ipairs(stood or {}) do far = math.max(far, math.sqrt((o.at.x - HOMES[1].x) ^ 2 + (o.at.y - HOMES[1].y) ^ 2)) end
  T.ok("all within five metres", far > 1 and far < 5, string.format("%.1f m", far)) T.shot("furniture")
  stand(FAR) T.wait(2200) T.ok("away: gone", Q.shown() == 0 and struck == 1, tostring(struck))
  stand(HOMES[1], 20) T.wait(2300) T.ok("back again: still there", Q.shown() == 6)
  T.emit("player_spawned") T.wait(2300) T.ok("after a load, too", Q.shown() == 6)
  stand(HOMES[1], 3) T.press("Put the furniture where I stand") T.ok("moving it costs nothing", T.purse() == 3200)
  T.toggle("Furniture I can see", false) T.wait(2200) T.ok("switched off: gone", Q.shown() == 0)
end)

T.case("what the others hear of your home", function()
  start() clockworks() buy(1) T.purse(5000) stand(HOMES[1])
  T.press("Kitchen ($1200)") T.press("Training corner ($900)") T.mark() T.wait(4500)
  local k, a = T.sent("at_home")
  T.ok("every four seconds: kitchen and training corner", k >= 1 and k <= 2 and a.kitchen == true and a.gym == true and a.dog == false and a.id == "starlet", tostring(k))
  T.set("rentTotal", 0) stand(FAR) w.minute = w.minute + 1440 T.set("rentLived", 1) T.mark() T.need("rentStep")() T.wait(150)
  local c, i = T.sent("income") T.ok("rent is income", c == 1 and i.kind == "rent" and i.sum == T.need("rentTotal"), tostring(c))
  T.press("Safe ($1000)") local ideas = Q.ideas({safe = 500})
  T.ok("three ideas for the day", #ideas == 3, table.concat(ideas, ", "))
end)

-- ---- 0.10.0: looking, dealing, paying, owning, selling, goals. The account is a stand-in that books when it is told to, so a load
-- can come between the order and the booking
local A = T.need("E", "=estate").more
local function clean()
  for _, t in ipairs({{"faults", "=looks"}, {"surveys", "=looks"}, {"agents", "=looks"}, {"been", "=looks"}, {"seller", "=talks"}, {"away", "=talks"}, {"state", "=keep"}, {"town", "=town"}, {"reached", "=steps"}, {"parts", "=steps"}, {"sold", "=sales"}, {"cmp", "=pages"}, {"notes", "=pages"}}) do
    local x = T.need(t[1], t[2]) for k in pairs(x) do x[k] = nil end
  end
  T.set("visit", nil, "=looks") T.set("rival", nil, "=talks") T.set("lot", nil, "=hammer") T.set("lost", -1000, "=loans") T.set("address", nil, "=keep") T.set("shelf", 0, "=steps") T.set("econ", nil, "=estate") T.set("econAt", -99999, "=estate")
  local owe = T.need("owed", "=estate") for i = #owe, 1, -1 do owe[i] = nil end
end
local function begin(...)                                     -- the whole catalogue; the switches named are on
  start(true) clean() T.later(clean)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 0)
  T.toggle("Key at the door", false) T.slide("Rent each day", 0) T.slide("Burglars, chance a day", 0)
  T.set("visit", {k = "nobody", at = 1e12}, "=people")
  for _, s in ipairs({...}) do T.toggle(s, true) end
end
local FAULTS, OTHERS = "Hidden faults and upkeep", "Other buyers and forced sales"
local function own(id, price) local h = pick(id) owned()[id] = true T.need("paid")[id] = price or h.price T.need("doors")[id] = {x = h.x, y = h.y, z = h.z} A.keep.of(id).wear = 0 return h end
local function at(day, hour) w.minute = day * 1440 + hour * 60 end
local function tick() T.need("E", "=estate").tick(vh.ticks()) end
local function every() for _, f in ipairs({"looks", "hammer", "keep", "sales"}) do A[f].tick(vh.ticks()) end end
local function account(sum)                                   -- an account that books when a.book() is called
  local a = {b = sum, orders = 0}
  T.purse(0)
  T.fakeVh("bank", function() return a.b end)
  T.fakeVh("bank_take", function(v) a.out, a.orders = v, a.orders + 1 return true, "asked" end)
  T.fakeVh("bank_add", function(v) a.into, a.orders = v, a.orders + 1 return true, "asked" end)
  function a.book() a.b = a.b - (a.out or 0) + (a.into or 0) a.last, a.out, a.into = a.out or a.into, nil, nil tick() end
  return a
end
local function late() T.set("till", vh.ticks() - 1, "=estate") tick() end      -- the bank had its time

T.case("money with a load in the middle", function()
  begin(FAULTS)
  luck(.5, 99)
  local a
  -- each: get ready, order it, was it done?; into: the money comes to you
  local function capri() own("capri") end
  local kinds = {
    {"a home", function() end, function() A.E.buy(pick("capri")) end, function() return owned().capri == true end, 158000},
    {"a mortgage worked out", function() end, function() A.E.buy(pick("capri"), 20, nil, {down = .3, rate = .006}) end, function() return owned().capri == true and A.loan.capri.left == 110600 end, 47400},
    {"a price you agreed on", function() A.talks.agree(pick("capri"), 140000) end, function() A.E.buy(pick("capri")) end, function() return owned().capri == true end, 140000},
    {"a deposit", function() A.talks.agree(pick("capri"), 140000) end, function() A.talks.hold(pick("capri")) end, function() return A.talks.held(pick("capri")) == 2800 end, 2800},
    {"a home with a deposit on it", function() A.talks.agree(pick("capri"), 140000) A.talks.of(pick("capri")).held = 2800 end, function() A.E.buy(pick("capri")) end, function() return owned().capri == true end, 137200},
    {"a survey", function() end, function() A.looks.order(pick("capri")) end, function() return A.looks.survey(pick("capri")) ~= nil end, nil},
    {"an instalment", function() capri() A.loan.capri = {left = 9000, days = 9, rate = .006, amount = 10000, open = 1060, missed = 0, due = true} end, tick, function() return A.loan.capri.open == 0 end, 1060},
    {"a mortgage paid off", function() capri() A.loan.capri = {left = 90000, days = 9, rate = .006, amount = 100000, open = 0, missed = 0} end, function() use("my:capri", "Pay it off") end, function() return A.loan.capri == nil end, 90000},
    {"a part paid early", function() capri() A.loan.capri = {left = 90000, days = 9, rate = .006, amount = 100000, open = 0, missed = 0} end, function() A.loans.extra("capri", 20000) end, function() return A.loan.capri.left == 70000 end, 20000},
    {"a new rate", function() capri() A.loan.capri = {left = 90000, days = 9, rate = .009, amount = 100000, open = 0, missed = 0} end, function() A.loans.refinance("capri", 30) end, function() return A.loan.capri.days == 30 and A.loan.capri.rate == .006 end, 900},
    {"a loan on the home", capri, function() A.loans.second("capri", 40000) end, function() return A.loan.capri ~= nil and A.loan.capri.left == 40000 end, -40000},
    {"builders", capri, function() A.keep.build(pick("capri"), "up", 1) end, function() return A.keep.of("capri").build ~= nil end, 12640},
    {"a repair", function() capri() T.need("faults", "=looks").capri = {f = {roof = 2}, known = {roof = T.need("S", "=people").day()}} end, function() A.keep.fix(pick("capri"), "roof", false) end, function() return A.keep.fixing(pick("capri"), "roof") end, 11060},
    {"running costs", function() capri() A.keep.of("capri").acct = 480 end, function() A.keep.pay("capri") end, function() return A.keep.account("capri") == 0 end, 480},
    {"a sale", function() capri() A.sale.capri = {ask = 2, offer = 150000, days = 3} end, function() A.accept("capri") end, function() return not owned().capri end, -145500},
    {"a part exchange", function() capri() end, function() A.talks.swap(pick("fairway"), pick("capri")) end, function() return owned().fairway == true and not owned().capri end, 620000 - 145360},
    {"a forced sale", function() A.hammer.set(pick("capri"), {.55, .6}, .02) T.need("lot", "=hammer").by = "you" end, function() T.need("won", "=hammer")(pick("capri")) end, function() return owned().capri == true and A.keep.account("capri") == 3160 end, 79000},
    {"money you are owed", function() T.purse(20000) end, function() A.owe(6000, "Rent", "rent") tick() end, function() return #T.need("owed", "=estate") == 0 end, -6000},
  }
  local function fresh(kind) T.set("deal", false, "=estate") T.set("late", nil, "=estate") T.set("nextOwe", 0, "=estate") clean() for _, t in ipairs({"owned", "paid", "doors", "extras"}) do for k in pairs(T.need(t)) do T.need(t)[k] = nil end end
    for _, t in ipairs({A.loan, A.sale, A.works}) do for k in pairs(t) do t[k] = nil end end a = account(1000000) kind[2]() end
  for _, k in ipairs(kinds) do
    local name, act, done, sum = k[1], k[3], k[4], k[5]
    fresh(k) act()
    sum = sum or a.out
    local asked = T.need("deal", "=estate") ~= false and vh.store.get("home.deal", nil) ~= nil and not done()
    T.emit("player_spawned", {}) T.wait(40) tick()
    local waits = T.need("deal", "=estate") ~= false and not done()
    a.book() local once = done() and a.b == 1000000 - sum and a.orders == 1
    tick() late() T.emit("player_spawned", {}) tick()
    T.ok(name .. ": ordered, a load, booked: done once", asked and waits and once and a.orders == 1 and a.b == 1000000 - sum, string.format("asked %s, waits %s, once %s, %d orders, $%d", asked, waits, once, a.orders, 1000000 - a.b))
    fresh(k) act() T.emit("player_spawned", {}) T.wait(40) a.out, a.into = nil, nil a.b = 777000 late()      -- an older save: the order is gone, and the account is another
    T.ok(name .. ": an older save: not done, nothing taken", not done() and T.need("deal", "=estate") == false and a.b == 777000, "$" .. a.b)
    fresh(k) act() local lateSum = a.out or -a.into late() local no = not done()
    a.book()
    T.ok(name .. ": booked after it was given up: done all the same", no and done() and a.b == 1000000 - lateSum and a.orders == 1, string.format("no %s, done %s, $%d", no, done(), 1000000 - a.b))
  end
  fresh(kinds[1]) A.E.buy(pick("capri")) late() own("capri") a.book() T.wait(50)
  T.ok("booked late for a home that is yours by now: the money comes back", #T.need("owed", "=estate") == 1 or a.into == 158000, "$" .. tostring(a.into)) T.set("nextOwe", 0, "=estate") tick() a.book()
  T.ok("to the last dollar", a.b == 1000000 and #T.need("owed", "=estate") == 0, "$" .. a.b)
end)

T.case("what is wrong with a home, and a survey", function()
  begin(FAULTS)
  local h, L = pick("capri"), A.looks
  T.need("faults", "=looks").capri = {f = {damp = 2, noise = 2, pests = 1}, known = {}}
  T.ok("nothing is known at first", #L.known(h) == 0 and item("h:capri", "What is wrong with it").right == nil, "")
  at(10, 12) stand(h, 4)
  T.ok("by day you see the damp", L.look(h):find("dark patch", 1, true) ~= nil and #L.known(h) == 1 and L.cost(h, "damp") == 7900, tostring(L.cost(h, "damp")))
  T.ok("by day the street is quiet", L.look(h):find("Nothing strikes you", 1, true) == 1, "")
  at(10, 21) T.ok("in the evening you hear it", L.look(h):find("every word", 1, true) ~= nil and #L.known(h) == 2, "")
  T.purse(5000) local price = L.price(h) L.order(h)
  T.ok("a survey costs a few hundred", T.purse() == 5000 - price and price >= 100 and price <= 700, "$" .. price)
  T.mark() L.tick() T.ok("it takes three hours", #L.known(h) == 2, "")
  w.minute = w.minute + 180 L.tick() T.wait(60)
  T.ok("it finds the rest and writes", #L.known(h) == 3 and T.sent("mail") == 1 and L.survey(h) == true, tostring(#L.known(h)))
  T.ok("the page has them with a price", item("f:capri", "Termites").right == "$4,740" and item("h:capri", "What is wrong with it").right == A.money(L.sum(h)), item("f:capri", "Termites").right)
  L.draw(pick("starlet"), 100) T.ok("a motel room has none", L.of(pick("starlet")) == nil and item("h:starlet", "What is wrong with it") == nil, "")
  local c, most = 0, 0 for _, x in ipairs(LIST) do T.need("faults", "=looks")[x.id] = nil L.of(x) local n = 0 for _ in pairs((T.need("faults", "=looks")[x.id] or {f = {}}).f) do n = n + 1 end c, most = c + n, math.max(most, n) end
  T.value("faults in all homes", c) T.ok("three at the most", most <= 3, tostring(most))
  own("canal") T.need("faults", "=looks").canal = nil T.ok("a home you had before has none", L.of(h) ~= nil and L.of(pick("canal")) == nil, "")
end)

T.case("hidden faults come to light once it is yours, and grow", function()
  begin(FAULTS) luck(.5, 99) at(10, 12)
  local h, L = pick("capri"), A.looks
  T.need("faults", "=looks").capri = {f = {roof = 1}, known = {}}
  T.purse(0, 200000) use("h:capri", "Pay in full") settled() T.need("doors").capri = {x = h.x, y = h.y, z = h.z}
  local worth = A.value(h)
  T.mark() days("", 1) T.ok("not on the first day", #L.known(h) == 0, "") days("", 1)
  T.ok("then a letter says what and how much", #L.known(h) == 1 and T.sent("mail") >= 1 and L.cost(h, "roof") == 11060, tostring(L.cost(h, "roof")))
  T.ok("the home is worth less by that", A.value(h) <= worth - 11000, A.value(h) .. " of " .. worth)
  days("", 5) T.ok("five days later it is a quarter dearer", L.cost(h, "roof") == 13830, tostring(L.cost(h, "roof")))
  days("", 40) T.ok("twice as dear at the most", L.cost(h, "roof") == 22120, tostring(L.cost(h, "roof")))
  A.keep.of("capri").acct, A.keep.of("capri").due = 0, nil T.purse(0, 100000) A.keep.fix(h, "roof", false) settled() T.ok("a firm comes", A.keep.fixing(h, "roof") and select(2, T.purse()) == 100000 - 22120, "$" .. select(2, T.purse())) days("", 1)
  T.ok("repaired at noon", #L.known(h) == 0 and not A.keep.fixing(h, "roof"), "")
end)

T.case("a viewing with the agent", function()
  begin(FAULTS) at(10, 12)
  local h, L = pick("capri"), A.looks
  local i = L.agent(h)
  T.need("faults", "=looks").capri = {f = {damp = 1}, known = {}}
  T.mark() L.book(h, 1) local _, d = T.sent("date_add")
  T.ok("an appointment in two hours, for the Planner", type(d) == "table" and d.hour == 14 and L.when(L.visit()) == "today 14:00", L.when(L.visit()))
  stand(h, 5) L.tick() T.ok("nobody is there yet", L.visit().met == nil, "")
  at(10, 13) L.tick() T.wait(100)
  T.ok("an hour before they wait", T.panel() and T.panel().name == L.AGENTS[i][1], T.panel() and T.panel().name or "nobody")
  T.shot("agent") T.answer("good") T.wait(120) T.answer("bad") T.wait(120) T.answer("area") T.wait(120)
  local asked for _, o in ipairs(T.panel().options) do if o.id == "good" then asked = o.why end end
  T.ok("every question once", asked == "You have asked that", tostring(asked))
  T.answer("take") T.wait(120) T.answer("why") T.wait(120) T.ok("why they sell", T.panel().text == A.talks.why(h), T.panel().text)
  T.answer("bye") T.wait(60) T.ok("they trust you a little more", L.trust(i) == 55 and L.visit() == nil, tostring(L.trust(i)))
  stand(FAR) L.book(h, 3) at(11, 13) T.mark() L.tick()
  T.ok("not there: they remember it", L.trust(i) == 40 and L.visit() == nil and T.sent("mail") == 1 and T.told("missed the viewing"), tostring(L.trust(i)))
  L.book(h, 3) L.cancel() T.ok("called off in time: no harm", L.trust(i) == 40 and L.visit() == nil, tostring(L.trust(i)))
  for a = 1, 4 do local c = 0 for _, x in ipairs(LIST) do if L.agent(x) == a then c = c + 1 end end T.value(L.AGENTS[a][1] .. ": homes", c) end
end)

T.case("the agent stands at the door", function()
  begin(FAULTS) clockworks() at(10, 13)
  local s, here = T.need("S", "=people"), vh.native("PLAYER::PLAYER_PED_ID")
  local person, leave, room, made = s.person, s.leave, s.room, nil
  s.person = function(o) made = {ped = here, gone = o.gone, o = o} return made end s.room = function() return 2 end
  s.leave = function(q, why) if q and not q.over then q.over = true if q.gone then q.gone(why or "done", q) end end end
  T.set("look", function() return 1 end, "=people") T.later(function() s.person, s.leave, s.room = person, leave, room end)
  local h = pick("capri") A.looks.book(h, 1) at(10, 14) stand(h, 5) A.looks.tick() T.wait(200)
  T.ok("somebody with a name, at the home for sale", made ~= nil and made.o.name == A.looks.AGENTS[A.looks.agent(h)][1] and math.abs(made.o.at.x - h.x) < 3, made and made.o.name or "nobody")
  made.o.on_use(made) T.wait(100) T.ok("you talk to them", T.panel() and #T.panel().options == 8, "")
  T.answer("offer") T.wait(100) T.ok("an offer at once", T.panel() and T.panel().text:find("You say", 1, true) ~= nil and made.over == true and Q.door == nil, T.panel() and T.panel().text or "none")
end)

T.case("haggling", function()
  begin() at(10, 12)
  local h, R = pick("capri"), A.talks
  T.need("seller", "=talks").capri = {why = 4, floor = .92, since = T.need("S", "=people").day()}
  local s = R.of(h)
  T.ok("15 % less without a reason: no", R.offer(h, 15, "none") == "no" and R.agreed(h) == nil, "")
  local how, price = R.offer(h, 10, "none")
  T.ok("10 %: they name their own price", how == "counter" and price == 150000 or price == 145000 or price > 142200, tostring(price))
  T.ok("8 % is what they take", price == A.rounded(158000 * .95), tostring(price))
  R.take(h) T.ok("agreed: the page and the payment know it", A.price(h) == price and T.phone("estate", "h:capri")[1].right == A.money(price), T.phone("estate", "h:capri")[1].right)
  T.purse(0, 200000) use("h:capri", "Pay in full") settled() T.ok("paid is what was agreed", select(2, T.purse()) == 200000 - price and owned().capri == true, "$" .. 200000 - select(2, T.purse()))
  T.need("seller", "=talks").keyhouse = {why = 4, floor = .92, since = T.need("S", "=people").day() - 10}
  h = pick("keyhouse")
  T.ok("a true reason helps: ten days for sale", R.offer(h, 10, "long") == "yes" and R.state(h) ~= nil, "") R.of(h).deal, R.of(h).till = nil, nil
  T.ok("two more, then it is enough for a day", R.offer(h, 15, "none") == "no" and R.offer(h, 15, "none") == "no" and R.offer(h, 3, "cash") == "later" and R.left(h) == 0, tostring(R.left(h)))
  noon() T.ok("three more tomorrow", R.left(h) == 3, tostring(R.left(h)))
  T.ok("who promises to pay in full gets no mortgage", R.offer(h, 6, "cash") == "yes" and A.noLoan(h) == "You said you pay in full", tostring(A.noLoan(h)))
  local held = A.price(h) noon() T.ok("the price holds until the next night", A.price(h) == held, "") noon() T.ok("and no longer", A.price(h) == 112000 and R.state(h) == nil, tostring(A.price(h)))
  T.answer(nil) R.panel(h) T.ok("at the door it is one question", T.panel() and T.panel().text:find("You say", 1, true) ~= nil and #T.panel().options == 4, "")
end)

T.case("a deposit", function()
  begin() at(10, 12) T.purse(5000, 300000)
  local h, R = pick("capri"), A.talks
  R.agree(h, 140000) R.hold(h) T.ok("2 % hold it for three days", T.purse() == 2200 and R.held(h) == 2800 and R.state(h).till == T.need("S", "=people").day() + 3, "$" .. T.purse())
  T.ok("not twice", R.whyNot(h) ~= nil, tostring(R.whyNot(h)))
  T.mark() use("h:capri", "Pay in full") settled() local _, tax = T.sent("untaxed")
  T.ok("it counts when you buy", owned().capri == true and select(2, T.purse()) == 300000 - 137200 and T.need("paid").capri == 140000, "$" .. select(2, T.purse()))
  h = pick("keyhouse") T.purse(5000, 1000) R.hold(h) T.ok("also without a better price", R.held(h) == 2240 and A.price(h) == 112000, tostring(R.held(h)))
  T.mark() for _ = 1, 3 do noon() end T.ok("on the last day a letter", T.sent("mail") == 1 and R.held(h) == 2240, tostring(T.sent("mail")))
  noon() T.ok("then it is gone, and you hear it", R.held(h) == 0 and T.told("the deposit is gone"), T.notices())
end)

T.case("somebody else wants it", function()
  begin(OTHERS) at(10, 12) luck(.5, 99)
  local h, R = pick("capri"), A.talks
  T.mark() R.wants(h, 1) local r = R.rival(h)
  T.ok("a name, a first bid, a letter", r ~= nil and r.bid == 150000 and r.limit == 158000 and T.sent("mail") == 1, r and tostring(r.bid))
  T.ok("below their limit they go on", R.bid(h, 153000) == false and R.rival(h).bid == 156000, tostring(R.rival(h).bid))
  T.ok("above it the home is promised to you", R.bid(h, 159000) == true and R.rival(h) == nil and A.price(h) == 159000, tostring(A.price(h)))
  R.of(h).deal = nil R.wants(h, 1) noon()
  T.ok("no answer: sold at noon", R.gone(h) and T.told("sold to") and #A.forSale() == #LIST - 1, tostring(#A.forSale()))
  T.purse(0, 300000) A.E.buy(h) T.ok("nobody buys a sold home", not owned().capri, T.notices())
  T.ok("its page says so", (T.phone("estate", "h:capri"))[1].text:find("Somebody else has it", 1, true) == 1, "")
  for _ = 1, 4 do noon() end T.ok("four days later it is back", not R.gone(h) and #A.forSale() == #LIST, tostring(#A.forSale()))
  h = pick("capri") R.agree(h, 140000) R.of(h).held = 2800 A.fav.capri = true luck(.5, 1) noon() T.ok("a reserved home is left alone", R.rival(h) == nil, "") A.fav.capri = nil
end)

T.case("a forced sale", function()
  begin(OTHERS, FAULTS) at(10, 12) luck(.5, 99) T.purse(0, 200000)
  local h, M = pick("capri"), A.hammer
  T.mark() M.set(h, {.6, .55}, .05)
  T.ok("told the day before, from half the price", M.lot().bid == 79000 and T.sent("mail") == 1 and T.sent("date_add") == 1 and M.why() == "Not before 14:00 on the day", tostring(M.lot().bid))
  at(11, 14) T.ok("open from 14:00", M.open() and M.why() == nil, tostring(M.why()))
  T.mark() M.bid() T.ok("your bid", M.lot().by == "you" and M.lot().bid == 79000 and M.why() == "The highest bid is yours", "")
  T.set("nextAt", 0, "=hammer") M.tick(vh.ticks()) local first = M.lot().by
  T.ok("one of them goes on", first ~= "you" and M.lot().bid == 79000 + M.lot().step, tostring(first))
  local bids = 0 while M.lot().state ~= "over" and bids < 60 do if M.lot().by ~= "you" then M.bid() end T.set("nextAt", 0, "=hammer") M.tick(vh.ticks()) bids = bids + 1 end
  settled() local paid = 200000 - select(2, T.purse())
  T.ok("three calls, and it is yours a step above the best limit", owned().capri == true and paid > 94800 and paid <= 94800 + 2 * M.lot().step and T.told("going twice"), "$" .. paid)
  T.ok("the fees nobody paid come with it", A.keep.account("capri") == 7900, tostring(A.keep.account("capri")))
  h = pick("keyhouse") T.set("lot", nil, "=hammer") M.set(h, {.9}, 0) at(12, 18) M.tick(vh.ticks())
  T.ok("without you somebody else has it", A.talks.gone(h) and M.lot().state == "over", "")
  T.set("lot", nil, "=hammer") luck(.5, 1) M.noon() T.ok("now and then there is one", M.lot() ~= nil and M.home().kind ~= "room" and M.home().price < 200000, M.home() and M.home().id)
end)

T.case("part exchange", function()
  begin() at(10, 12) local h, o, R = pick("fairway"), own("capri"), A.talks
  A.loan.capri = {left = 45360, days = 9, rate = .006, amount = 100000, open = 0, missed = 0}
  T.ok("92 % of its worth less the mortgage", R.credit(o) == 100000, tostring(R.credit(o)))
  T.purse(0, 519999) T.ok("not with a dollar short", R.whyNoSwap(h, o) == "Not enough money", tostring(R.whyNoSwap(h, o)))
  T.purse(0, 600000) R.swap(h, o) settled()
  T.ok("one booking: the new home for the old one", owned().fairway == true and not owned().capri and A.loan.capri == nil and select(2, T.purse()) == 80000, "$" .. select(2, T.purse()))
  T.ok("both are written down", A.sales.sold()[1].name == "Gulf Breeze House" and T.need("paid").fairway == 620000, "")
  T.ok("not for a cheaper one", R.whyNoSwap(pick("capri"), h) == "It has to be a dearer home", tostring(R.whyNoSwap(pick("capri"), h)))
end)

T.case("prices by part of town", function()
  begin() T.toggle("Prices move", true) at(10, 12) local n = T.need("town", "=town")
  T.ok("eighteen parts", #A.town.areas == 18, tostring(#A.town.areas))
  local market = T.need("market", "=estate") T.keep(market) for k in pairs(market) do market[k] = nil end
  math.randomseed(7) local name = pick("capri").area
  T.emit("headlines", {list = {{text = "Shots at the harbour", kind = "crime", area = name, day = 1}, {text = "Another robbery", kind = "crime", area = name, day = 1}}}) T.wait(60)
  T.emit("headlines", {list = {{text = "Shots at the harbour", kind = "crime", area = name, day = 1}}}) T.wait(60)
  T.ok("each headline counts once", math.abs(T.need("push", "=town")[name].by + .04) < 1e-9, tostring(T.need("push", "=town")[name].by))
  A.town.noon() T.ok("two robberies: prices fall there", n[name].i < .975 and n[name].i > .94 and n[name].why == "Another robbery", tostring(n[name].i))
  T.emit("area_name", {area = name, value = 100, known = true}) T.wait(60)
  for _ = 1, 80 do A.town.noon() end T.ok("a good name lifts them", n[name].i > 1.03 and n[name].i <= 1.25 and #n[name].hist == 30, tostring(n[name].i))
  T.ok("the price follows", A.price(pick("capri")) > 158000 and T.phone("estate", "area:" .. name)[1].kind == "chart", A.money(A.price(pick("capri"))))
  for _ = 1, 100 do T.need("push", "=town")[name] = {by = -1, why = "x"} A.town.noon() end T.ok("never below 80 %", n[name].i >= .8, tostring(n[name].i))
  T.toggle("Prices move", false) T.ok("switched off: as listed", A.price(pick("capri")) == 158000, tostring(A.price(pick("capri"))))
end)

T.case("a mortgage worked out by yourself", function()
  begin() at(10, 12) local L = A.loans
  T.near("20 % down, 30 days: 0.6 % a day", L.rate(20, 30), .006, 1e-9) T.near("half down is cheaper", L.rate(50, 30), .005, 1e-9) T.near("sixty days are dearer", L.rate(20, 60), .007, 1e-9)
  T.ok("10 % down only with a score", L.why(pick("capri"), 10) == nil, "") T.emit("economy", {score = 500, late = false, broke = false}) T.wait(60)
  T.ok("a bad score: dearer, and no 10 %", L.rate(20, 30) == .009 and L.why(pick("capri"), 10) ~= nil, tostring(L.rate(20, 30)))
  T.emit("economy", {score = 760}) T.wait(60) T.near("a good one: 0.4 %", L.rate(20, 30), .004, 1e-9)
  T.set("econAt", -99999, "=estate")
  T.ok("the interest is what is really taken", L.interest(1000, 10, .01) == 55, tostring(L.interest(1000, 10, .01)))
  T.purse(0, 100000) own("capri") A.loan.capri = {left = 60000, days = 30, rate = .009, amount = 100000, open = 0, missed = 0}
  L.extra("capri", 30000) settled() T.ok("half of it early: half the instalment", A.loan.capri.left == 30000 and L.first(30000, 30, .009) == 1270, tostring(A.loan.capri.left))
  L.refinance("capri", 10) settled() T.ok("a new rate for 1 %", A.loan.capri.rate == .005 and A.loan.capri.days == 10 and select(2, T.purse()) == 100000 - 30000 - 300, "$" .. select(2, T.purse()))
  T.ok("60 % of the worth in all", L.room("capri") == 64800, tostring(L.room("capri")))
  L.second("capri", 64800) settled() T.ok("a second loan joins the first", A.loan.capri.left == 94800 and L.room("capri") == 0 and select(2, T.purse()) == 134500, tostring(A.loan.capri.left))
  L.pause("capri") local left, bank = A.loan.capri.left, select(2, T.purse()) for _ = 1, 3 do noon() end T.wait(500) settled()
  T.ok("three days without an instalment, with interest", A.loan.capri.left > left and A.loan.capri.pause == nil and select(2, T.purse()) == bank and L.whyNoPause("capri") == "Once for each mortgage", tostring(A.loan.capri.left))
end)

T.case("when an instalment is missing", function()
  begin() at(10, 12) local L, a = A.loans, account(10) own("capri")
  A.loan.capri = {left = 30000, days = 10, rate = .006, amount = 100000, open = 0, missed = 0}
  local mails, texts = 0, {} T.mark()
  for i = 1, 4 do T.mark() noon() tick() local _, m = T.sent("mail") texts[i] = type(m) == "table" and m.text or "" end
  T.ok("first a hint, then a fee, an offer, the last warning", texts[1]:find("pause", 1, true) and texts[2]:find("fee of", 1, true) and texts[3]:find("buy the home", 1, true) and texts[4]:find("last warning", 1, true) and owned().capri == true, texts[4])
  T.ok("from the third on the bank buys it", L.canQuick("capri") and L.quick("capri") == math.floor(158000 * .8) - A.left("capri"), tostring(L.quick("capri")))
  noon() tick() local owe = T.need("owed", "=estate")[1]
  T.ok("the fifth: gone, and what is over is yours", not owned().capri and owe ~= nil and owe.sum > 70000 and A.sales.sold()[1].taken == true, owe and tostring(owe.sum))
  T.near("the next loan is dearer for a while", L.rate(20, 30), .008, 1e-9)
  own("keyhouse") A.loan.keyhouse = {left = 9000, days = 10, rate = .006, amount = 100000, open = 0, missed = 0}
  for i = 1, 7 do T.set("econ", {late = true, score = 640}, "=estate") T.set("econAt", vh.ticks(), "=estate") T.mark() noon() end
  T.ok("with Economy: late bills are warned of", owned().keyhouse == true and A.loan.keyhouse.late == 7 and L.canQuick("keyhouse"), tostring(A.loan.keyhouse and A.loan.keyhouse.late))
  T.set("econAt", vh.ticks(), "=estate") noon() T.ok("eight days in a row: gone", not owned().keyhouse, "")
  T.set("econAt", -99999, "=estate")
end)

T.case("upkeep, builders and what they build", function()
  begin(FAULTS) at(10, 12) luck(.5, 99) local K, h = A.keep, own("capri") T.purse(5000, 500000)
  local run = K.costs(h) T.ok("0.1 % a day", run == 158, tostring(run))
  T.ok("the rent pays it first", K.settle(1000) == 842 and K.account("capri") == 0, "") T.ok("without rent it adds up", K.settle(0) == 0 and K.account("capri") == 158 and K.of("capri").due == true, tostring(K.account("capri")))
  K.tick() T.wait(50) T.ok("from $100 on it is asked for", K.account("capri") == 0 and T.purse() == 5000 - 158, "$" .. T.purse())
  K.settle(0) T.set("econ", {score = 640}, "=estate") T.set("econAt", vh.ticks(), "=estate") T.mark() K.tick() local n, b = T.sent("bill")
  T.ok("with Economy it is a bill, once", n == 1 and b.amount == 158 and K.account("capri") == 0 and T.purse() == 4842, tostring(n)) T.set("econAt", -99999, "=estate")
  days("", 10) T.ok("wear: 0.6 a day, up to 20 nobody minds", math.abs(K.of("capri").wear - 6) < .01 and A.value(h) == 158000, tostring(K.of("capri").wear))
  K.of("capri").wear = 60 T.ok("above it the price falls", A.value(h) == 142200, tostring(A.value(h)))
  stand(h, 3) T.purse(5000) K.fix(h, "fresh", true) T.till(6000, function() return K.of("capri").wear == 0 end) T.ok("your own hands: 60 % of the price, four hours", K.of("capri").wear == 0 and T.purse() == 5000 - 3410, "$" .. 5000 - T.purse()) T.wait(300) T.till(3000, function() return not T.need("busy") end)
  stand(FAR) K.of("capri").acct, K.of("capri").due = 0, nil T.purse(0, 500000) K.build(h, "up", 1) settled() T.ok("builders: 8 %, three days", select(2, T.purse()) == 500000 - 12640 and K.of("capri").build.days == 3, "$" .. select(2, T.purse()))
  T.ok("one firm at a time", K.whyNoBuild(h, 1) == "The builders are at work", "") days("", 3) K.of("capri").wear = 0
  T.ok("then it is worth a tenth more", K.of("capri").up == 1 and A.value(h) == 173800, tostring(A.value(h)))
  luck(.5, 1) K.build(h, "panels", 2) settled() days("", 2) T.ok("Fast Eddie hits a pipe", K.of("capri").build ~= nil and K.of("capri").build.late == true, "") days("", 1)
  T.ok("a day later it is done, and costs are cut in half", K.has(h, "panels") and K.costs(h) == 79, tostring(K.costs(h)))
  T.ok("a studio brings a quarter more rent", (function() K.of("capri").ext.studio = true return K.rent(h, 1000) end)() == 1300, tostring(K.rent(h, 1000)))
  T.ok("not every home takes everything", not K.fits(pick("starlet"), "studio") and K.fits(h, "studio"), "")
  local t = pick("canal") own("canal") T.toggle(FAULTS, false) K.of("canal").wear = 90 T.ok("switched off: no costs, no wear", K.costs(t) == 0 and A.value(t) == t.price and K.settle(500) == 500, "")
end)

T.case("the insurance, cameras and burglars", function()
  begin(FAULTS) at(10, 12) local K, h = A.keep, own("capri") T.need("extras").capri = {safe = true} T.slide("Burglars, chance a day", 20) stand(FAR) T.purse(0)
  local function night2() T.set("safe", 1000) w.minute = w.minute + 1440 T.need("rentStep")() return T.need("safe") end
  luck(.5, 20) T.ok("20 % are gone", night2() == 800, tostring(T.need("safe")))
  K.insure("capri") T.mark() T.ok("insured: half of it comes back", night2() == 800 and T.need("owed", "=estate")[1].sum == 100, "")
  T.set("nextOwe", 0, "=estate") tick() T.ok("into your wallet", T.purse() >= 100 and #T.need("owed", "=estate") == 0, "$" .. T.purse())
  K.of("capri").ext = {cameras = true} T.ok("cameras: they take half", night2() == 900, tostring(T.need("safe")))
  local _, i = K.costs(h) T.ok("and the insurance costs half", i == 40, tostring(i))
end)

T.case("guests by the night", function()
  begin(FAULTS) at(10, 12) local K, h = A.keep, own("capri") T.slide("Rent each day", 2)
  K.setGuests(h, 2) local usual = Q.base(h)
  luck(.5, 60) local got = K.rent(h, usual) T.ok("a fair price: 1.8 times the rent, less the cleaning", got == math.floor(usual * 1.8) - 25, got .. " of " .. usual)
  T.ok("they leave a note", #K.guests(h).notes == 1 and K.guests(h).stays == 1, "") luck(.5, 75) T.ok("not every night", K.rent(h, usual) == 0, "")
  local was = K.stars(h) K.of("capri").wear = 80 T.ok("wear costs stars", K.stars(h) < was - 2, string.format("%.1f, %.1f", was, K.stars(h)))
  luck(.5, 6) for _ = 1, 9 do K.rent(h, usual) end T.ok("bad notes, and fewer come", K.guests(h).stars < 2.5 and K.guests(h).stays == 10 and #K.guests(h).notes == 5, string.format("%.1f", K.guests(h).stars))
  local real, sum = math.random, {} K.of("capri").wear = 0
  for level = 1, 3 do K.guests(h).stars, K.guests(h).stays = 3.6, 10 K.setGuests(h, level) sum[level] = 0
    for d = 1, 100 do math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then return d end return b and a or 1 end K.guests(h).stars = 3.6 K.of("capri").wear = 0 sum[level] = sum[level] + K.rent(h, usual) end math.random = real
    T.value(K.LEVELS[level][1] .. ": of the usual rent in 100 days, %", math.floor(sum[level] / usual)) end
  T.ok("on average a little more than a tenant, never double", sum[1] > usual * 95 and sum[2] > usual * 100 and sum[3] < usual * 200, math.floor(sum[1] / usual) .. ", " .. math.floor(sum[2] / usual) .. ", " .. math.floor(sum[3] / usual))
  K.setGuests(h, nil) T.ok("no more guests: the rent as before", K.rent(h, usual) == usual, "")
end)

T.case("letters, your address, a housewarming, your car", function()
  begin(FAULTS) at(10, 16) luck(.5, 99) local K, h = A.keep, pick("canal")
  T.purse(20000, 200000) use("h:canal", "Pay in full") settled() T.need("doors").canal = {x = h.x, y = h.y, z = h.z}
  T.ok("a first letter is in the letterbox", K.letters("canal") == 1 and item("post:canal", "Welcome to the street") ~= nil, tostring(K.letters("canal")))
  K.post("canal", "Building market", "10 % off", "coupon") local full = K.upCost(h, 1) K.read("canal") T.ok("a coupon counts once it is read", K.letters("canal") == 0 and K.upCost(h, 1) < full * .93, K.upCost(h, 1) .. " of " .. full)
  K.setAddress("canal") T.mark() T.emit("docs_ask", {}) T.wait(100) local _, d = T.sent("docs") local said for _, f in ipairs(d.list[1].items[1].fields) do if f[1] == "Your address" then said = f[2] end end
  T.ok("the deed names your address", said == "yes" and #d.list == 1, tostring(said))
  stand(h, 3) T.purse(500) Q.mood("canal", 0) local _, before = Q.neighbour("canal", 1) K.warming(h) local _, after = Q.neighbour("canal", 1)
  T.ok("a housewarming: the neighbours like you", T.purse() == 380 and after == before + 25, before .. " to " .. after) T.ok("once", K.whyNoWarming(h) ~= nil, "")
  T.fake("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return vh.native("PLAYER::PLAYER_PED_ID") end) T.fake("ENTITY::DOES_ENTITY_EXIST", true)
  K.noteCar("canal") T.mark() K.toCar("canal") T.wait(60) local _, to = T.sent("guide_to") T.ok("a note where the car stands", type(to) == "table" and math.abs(to.x - w.at.x) < .1, "")
end)

T.case("selling by yourself", function()
  begin(FAULTS) at(10, 12) local X, h = A.sales, own("capri") T.purse(0, 1000)
  X.start("capri", 2) luck(.5, 99) noon() T.ok("nobody every day", A.sale.capri.visit == nil, "") luck(.5, 1) T.mark() noon()
  T.ok("a buyer wants to see it", A.sale.capri.visit ~= nil and T.sent("mail") == 1 and T.sent("date_add") == 1 and not A.sale.capri.offer, "")
  luck(.5, 50) w.minute = w.minute // 1440 * 1440 + 1440 + A.sale.capri.visit.hour * 60 stand(h, 4) X.tick() T.wait(100) T.ok("they are at the door", T.panel() and T.panel().text:find("the owner", 1, true) ~= nil, T.panel() and T.panel().text)
  T.answer("plain") T.wait(120) local s = A.sale.capri T.ok("an offer without the agent's 3 %", s.offer ~= nil and s.offer >= 150000 and A.net("capri", s.offer) == s.offer and s.visit == nil, tostring(s.offer))
  s.offer, s.limit = 150000, 153500 T.ok("once you may ask for more", X.more("capri", 2) == "yes" and s.offer == 153000 and X.more("capri", 2) == nil, tostring(s.offer))
  s.tried = nil T.ok("the last word", X.more("capri", 2) == "last" and s.offer == 153000, "") s.tried, s.limit = nil, 140000 T.ok("too much: gone", X.more("capri", 4) == "gone" and s.offer == nil, "")
  s.offer, s.days, s.cond = 150000, 3, "bank" T.mark() use("my:capri", "Accept") T.ok("their bank first", owned().capri == true and s.wait ~= nil and T.need("deal", "=estate") == false, "") stand(FAR)
  w.minute = w.minute // 1440 * 1440 + 720 noon() noon() T.ok("two days later it said yes", s.wait == nil and s.cond == nil and s.offer == 150000, "") T.mark() use("my:capri", "Accept") settled()
  local n, i = T.sent("income") T.ok("sold: all of it is yours", not owned().capri and select(2, T.purse()) == 151000, "$" .. select(2, T.purse()))
  T.ok("Economy hears of the sale, once, with what it had cost", n == 1 and i.kind == "sale" and i.sum == 150000 and i.cost == 150000, tostring(n)) T.ok("the list has it", X.sold()[1].offer == 150000 and X.sold()[1].paid == 158000 and item("sold", "Profit in all").right == "-$8,000", item("sold", "Profit in all").right)
  own("keyhouse") T.need("faults", "=looks").keyhouse = {f = {roof = 2}, known = {roof = T.need("S", "=people").day()}} X.start("keyhouse", 2) A.sale.keyhouse.visit = {day = 0, hour = 12, name = "Test Buyer"}
  luck(.5, 50) X.show("keyhouse", "quiet") T.ok("said nothing: they find it and want it repaired", A.sale.keyhouse == nil or A.sale.keyhouse.cond == "repair" or A.sale.keyhouse.visit == nil, "")
  X.offer("keyhouse", .97, "repair") T.mark() use("my:keyhouse", "Accept") T.ok("not sold before that", owned().keyhouse == true and T.told("first the repairs"), T.notices())
end)

T.case("the ladder and the parts of town", function()
  begin() at(10, 12) local G = A.steps
  T.ok("the first step names the cheapest room", G.at() == 1 and (select(2, G.next())):find("$1,500", 1, true) ~= nil, select(2, G.next()))
  own("starlet") T.mark() G.check() T.ok("a room: a title", G.at() == 2 and T.sent("title") == 1, tostring(G.at()))
  own("capri") A.loan.capri = {left = 1, days = 1, rate = .006, amount = 1, open = 0, missed = 0} G.check() T.ok("a house: three steps at once, but a mortgage is on it", G.at() == 5, tostring(G.at()))
  A.loan.capri = nil G.check() T.ok("paid off", G.at() == 6, tostring(G.at())) own("canal") G.check() T.ok("three homes let", G.at() == 7, tostring(G.at()))
  own("fairway") G.check() T.ok("the villa: all of it", G.at() == nil and G.next() == nil, "") for k in pairs(owned()) do owned()[k] = nil end T.ok("sold again it stays", G.at() == nil and G.parts() >= 3, tostring(G.parts()))
  T.need("parts", "=steps")["x"] = nil T.ok("the page has every part of town", #T.phone("estate", "goals") >= 7 + 18, tostring(#T.phone("estate", "goals")))
end)

T.case("a mission, and an older save", function()
  begin(FAULTS, OTHERS) at(20, 12) luck(.5, 99) local L, day = A.looks, T.need("S", "=people").day
  local h = pick("capri") L.book(h, 1) A.hammer.set(pick("canal"), {.6}, 0) own("starlet") A.sale.starlet = {ask = 2, own = true, visit = {day = day(), hour = 12, name = "Test Buyer"}}
  at(21, 20) w.mission = true local E = T.need("E", "=estate") for _ = 1, 3 do T.wait(450) end
  T.ok("a mission in between: all of it is a day later", L.visit() ~= nil and L.visit().day == day() + 1 and A.hammer.lot().day == day() + 1 and A.sale.starlet.visit.day == day() + 1 and L.trust(L.agent(h)) == 50, tostring(L.visit() and L.visit().day - day()))
  T.slide("Rent each day", 2) T.purse(0) T.set("rentDay", 20) at(21, 13) T.wait(5200) local during = T.purse() w.mission = false T.till(5500, function() return T.purse() > 0 end)
  T.ok("noon waits for its end", during == 0 and T.purse() == 50, during .. ", " .. T.purse())
  A.talks.leave(pick("fairway"), 5) A.talks.agree(h, 140000, nil, day() + 3) A.keep.of("starlet").build = {what = "up", firm = 1, till = day() + 3, days = 3} L.order(h)
  at(3, 12) T.emit("player_spawned", {}) T.wait(1700) for _ = 1, 5 do noon() end T.wait(1100)
  T.ok("an older save, eighteen days back: no wait gets longer", not A.talks.gone(pick("fairway")) and A.talks.agreed(h) == nil and A.keep.of("starlet").build == nil and L.visit() == nil, "")
end)

T.case("every home against its hours of work", function()
  begin() local low, high, out = 1e9, 0, {}
  for _, h in ipairs(LIST) do local c = A.town.CURVE[h.kind] local v = h.price * (h.worn and .6 or 1) / A.town.WAGE
    if h.price / A.town.WAGE < c[1] or h.price / A.town.WAGE > c[2] then out[#out + 1] = h.id end low, high = math.min(low, v), math.max(high, v) end
  T.ok("each kind keeps to its line of the table", #out == 0, table.concat(out, ", ")) T.value("hours at the start, the cheapest", string.format("%.1f", low)) T.value("hours at the start, the dearest", string.format("%.0f", high))
  T.keep(T.need("earned", "=town")) T.need("earned", "=town").sum, T.need("earned", "=town").s = 0, 0 T.ok("in words", A.town.work(158000) == "About 40 hours of work" and A.town.work(1500) == "Less than an hour of work", A.town.work(158000))
  T.need("earned", "=town").sum, T.need("earned", "=town").s = 22000, 7200 T.ok("by what you really earn", A.town.work(110000) == "About 10 hours of work", A.town.work(110000))
end)

T.case("every page of the app", function()
  begin(FAULTS, OTHERS) at(10, 15) luck(.5, 99) T.purse(3000, 300000)
  own("capri") own("starlet") own("crosstown") A.works.crosstown = {done = 1} A.loan.capri = {left = 60000, days = 30, rate = .009, amount = 100000, open = 2500, missed = 3} A.sale.starlet = {ask = 2, offer = 2400, days = 2, cond = "bank", limit = 2500}
  A.keep.of("capri").ext = {studio = true} A.keep.of("capri").up = 1 A.keep.of("capri").wear = 44 A.keep.of("capri").acct = 320 A.keep.setGuests(pick("capri"), 2) A.keep.rent(pick("capri"), 1000) A.keep.post("capri", "Next door", "Hello") A.keep.of("capri").car = {x = 1, y = 1, z = 1}
  T.need("faults", "=looks").capri = {f = {roof = 2, noise = 2}, known = {roof = 1, noise = 1}} A.sales.done(pick("canal"), {sum = 5000, offer = 9000, bank = 4000, fee = 0})
  A.looks.book(pick("canal"), 3) A.talks.agree(pick("canal"), 60000) A.talks.wants(pick("keyhouse"), 1) A.hammer.set(pick("fairway"), {.6}, 0) A.pages.compare("canal") A.pages.compare("fairway")
  local seen, queue, bad, c = {[""] = true}, {""}, {}, 0
  while queue[1] and c < 400 do
    local path = table.remove(queue, 1) c = c + 1
    local ok, page = pcall(T.phone, "estate", path)
    if not ok or type(page) ~= "table" or #page == 0 or #page > 80 then bad[#bad + 1] = path .. ": " .. tostring(ok and #page or page) else
      for _, i in ipairs(page) do
        if #tostring(i.text or "") > (i.kind == "text" and 600 or 70) or #tostring(i.sub or "") > 90 or #tostring(i.right or "") > 40 then bad[#bad + 1] = path .. ": " .. tostring(i.text) .. " | " .. tostring(i.sub) .. " | " .. tostring(i.right) end
        if (i.kind == "button" or i.kind == "step") and not i.on or i.fields and #i.fields > 8 then bad[#bad + 1] = path .. ": " .. tostring(i.text) end
        if i.open and not seen[i.open] then seen[i.open] = true queue[#queue + 1] = i.open end
      end
    end
  end
  T.ok("each of them is whole", #bad == 0 and c > 100, c .. " pages; " .. table.concat(bad, "; "):sub(1, 400)) T.shot("app")
  local list = A.pages.waiting() T.ok("what waits for you stands first", #list >= 8 and T.phone("estate", "")[1].right ~= nil and item("", "Waiting for you") ~= nil, tostring(#list))
end)

-- the last one: off in the middle of a sleep, and on again with a home that is no longer for sale in the store
T.case("switched off and on again", function()
  start() buy(1) T.press("Safe ($1000)") T.press("Put money in")
  T.toggle("Morning report", false)
  local kept = T.need("safe")
  T.key("Sleep now") T.wait(1000)
  T.ok("asleep", w.dark == 1, "dark " .. tostring(w.dark))
  T.part("home", false) T.till(8000, function() return w.dark == 0 end)
  T.ok("nobody stays held", w.held == false, tostring(w.held))
  T.ok("the screen does not stay dark", w.dark == 0, "dark " .. tostring(w.dark))
  local mine = vh.store.get("home.owned", {})
  T.ok("the store has the home", mine.starlet == true, tostring(mine.starlet))
  mine.pegassi = true vh.store.set("home.owned", mine)
  T.mark() T.part("home", true) fakes() quick()
  T.ok("still yours, with the safe", owned().starlet == true and T.need("safe") == kept and T.says("In the safe") == "$" .. kept, T.says("In the safe"))
  T.ok("the penthouse is taken back", T.told("no longer for sale") and not owned().pegassi, T.notices())
  T.purse(0) T.press("Get my money back for a home no longer for sale")
  T.till(14000, function() return T.purse() >= 19500 end) T.wait(700)
  T.ok("$19,500 come back", T.purse() == 19500 and T.told("$19500 back"), "$" .. T.purse())
  T.press("Get my money back for a home no longer for sale") T.wait(200)
  T.ok("only once", T.purse() == 19500 and T.told("nothing to give back"), "$" .. T.purse())
end)
