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
    local put = T.need("parked", "=estate") for k in pairs(put) do put[k] = nil end
    T.set("deal", false, "=estate") T.set("late", nil, "=estate") T.set("quiet", 0, "=estate") T.set("stars", false, "=estate") T.need("E", "=estate").seeing = nil
    for _, t in ipairs({"loans", "sale", "fav", "works", "open", "counted"}) do t = T.need(t, "=estate") for k in pairs(t) do t[k] = nil end end
    for _, t in ipairs({"owned", "spots", "extras", "used", "paid", "doors", "empty"}) do t = T.need(t) for k in pairs(t) do t[k] = nil end end
    T.set("safe", 0) T.set("rentDay", w.minute // 1440) T.set("awake", 0) T.set("told", false) T.set("lastMinute", nil) T.set("shown", {})
  end
  empty()
  local bought = T.need("receipts").list for i = #bought, 1, -1 do bought[i] = nil end      -- the clock of this case may stand earlier: no question about what the last one bought
  T.later(function() empty() T.set("rentDay", -1) marks() end)
  T.purse(100000)
  marks()
  T.set("nextTick", 0) T.wait(20) T.need("E", "=estate").tick(vh.ticks()) T.wait(20)      -- once round everything that looks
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
  if not T.need("busy") and T.sent("slept") == 0 then return nil end      -- with long frames a short night is over by now
  T.till(12000, function() return not T.need("busy") end)
  T.wait(200)
  local _, s = T.sent("slept")
  return s
end

-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
panelCase("buying the four homes", function()
  start()
  T.mark() T.press("Buy the home I am standing at")
  T.ok("too far away: it says how far", T.told("the nearest one for sale is") and next(owned()) == nil and T.purse() == 100000, T.notices())
  T.ok("nothing yet", T.says("Your homes") == "0" and T.says("Nearest home of yours") == "none yet", T.says("Nearest home of yours"))
  for i, price in ipairs({2500, 6000, 9000, 14000}) do
    T.purse(100000) T.mark()
    stand(HOMES[i], 20) T.mark() T.wait(1200) T.ok(HOMES[i].name .. ": nothing from down the street", not T.told("is for sale: $"), T.notices())
    stand(HOMES[i], 5) T.till(3000, function() return T.told("is for sale: $" .. price) end)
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

local function homes() local c = 0 for _, h in ipairs(LIST) do if not h.land then c = c + 1 end end return c end
local function near(a, b) return math.abs(a - b) < .01 end
local function pick(id) for _, h in ipairs(LIST) do if h.id == id then return h end end error("no home " .. id) end
local function item(path, text)                              -- one row of the app
  for _, i in ipairs((T.phone("estate", path))) do if type(i) == "table" and i.text and i.text:find(text, 1, true) then return i end end
end
local function use(path, text) local i = item(path, text) if not i then error("the app has no " .. text .. " on " .. path, 2) end if i.why then return i.why end i.on(1) end
local function settled() T.till(9000, function() return not T.need("deal", "=estate") end) T.wait(100) end
local function noon() w.minute = w.minute + 1440 T.set("rentLived", 1) T.need("rentStep")() end      -- a day that was lived

panelCase("the catalogue", function()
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
  if vh.has("phone_call") then
    local note = item("h:peacock", "My note") T.ok("a note of your own, written in the phone", note.kind == "input" and note.value == "")
    note.on(("\u{FC}"):rep(70)) T.ok("sixty letters at most, none of them cut in two", utf8.len(item("h:peacock", "My note").value) == 60, item("h:peacock", "My note").value) item("h:peacock", "My note").on("") T.ok("and gone again", item("h:peacock", "My note").value == "")
  end
  use("h:peacock", "Remember it")
  T.ok("and one you remembered, however far", #T.need("marks") == 13 and item("fav", "Peacock Villa") ~= nil, #T.need("marks") .. " markers")
end)

panelCase("markers only when something changes", function()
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

panelCase("the app: finding a home", function()
  start(true)
  local page = T.phone("estate", "")
  T.ok("the start page", page[1].right == tostring(homes()) and item("", "My homes").right == "0", page[1].right)
  local budget = T.need("find", "=estate") T.keep(budget)
  budget.kind, budget.budget, budget.sort = 5, 1, 2
  page = T.phone("estate", "list")
  T.ok("villas, the cheapest first", page[4].text == "2 homes" and page[5].text == "Fairway Villa" and page[6].text == "Peacock Villa", page[4].text)
  budget.kind, budget.budget = 0, 2
  local all, some = true, 0
  for i, h in ipairs((T.phone("estate", "list"))) do if i > 4 then some = some + 1 if tonumber((h.right:gsub("[$,]", ""))) > 10000 then all = false end end end
  T.ok("up to $10,000", all and some >= 3, some .. " homes")
  T.mark() use("h:capri", "Go and see it") T.wait(700)
  local _, to = T.sent("guide_to")
  T.ok("a viewing leads the way", type(to) == "table" and to.name == "Gulf Breeze House" and tostring(T.task("home.estate")):find("Viewing", 1, true) ~= nil, tostring(T.task("home.estate")))
  stand(pick("capri"), 10) T.wait(1500)
  T.ok("there it ends, and the key shows the offer", T.sent("guide_off") == 1 and T.panel() ~= nil, T.notices())
end)

panelCase("buying from the account", function()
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
  T.toggle("Going home is a taxi ride", false) stand(FAR) T.press("Go home (nearest of mine)") T.till(6000, function() return w.went ~= nil and w.dark == 0 end) T.wait(300)
  T.ok("and home it goes", w.went ~= nil and near(w.went.x, h.x + 12), w.went and tostring(w.went.x) or "nowhere")
end)

panelCase("at the door", function()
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

panelCase("a mortgage", function()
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

panelCase("selling through the agency", function()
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

panelCase("a payment that never comes, and one after a restart", function()
  start(true)
  T.purse(0, 200000)
  T.fakeVh("bank_take", function() return true, "asked" end) T.mark()
  use("h:capri", "Pay in full")
  T.wait(300) T.ok("the bank has its time", T.need("deal", "=estate") ~= nil and T.need("till", "=estate") > vh.ticks() + 10000) T.set("till", vh.ticks() + 500, "=estate")
  T.till(3000, function() return not T.need("deal", "=estate") end)
  T.ok("nothing booked, nothing bought", not owned().capri and T.told("did not book"), T.notices())
  T.set("deal", {kind = "buy", k = "capri", sum = 158000, price = 158000, from = 358000}, "=estate") T.set("strict", true, "=estate") T.set("till", vh.ticks() + 3000, "=estate")
  T.wait(1000)
  T.ok("after a load the exact amount counts", owned().capri == true, T.notices())
  T.set("deal", {kind = "buy", k = "keysend", sum = 198000, price = 198000, from = 500000}, "=estate") T.set("strict", true, "=estate") T.set("till", vh.ticks() + 1500, "=estate")
  T.wait(2500)
  T.ok("another amount is another save's account", not owned().keysend, T.notices())
end)

panelCase("a home that needs work", function()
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

panelCase("real doors", function()
  start(true)
  local h = pick("capri")
  local function door(id, by, locked, lockable) return {id = id, x = h.x + by, y = h.y, z = h.z, locked = locked, lockable = lockable ~= false} end
  w.doors = {door(1, 3, true), door(2, 9, true), door(3, 5, true, false), door(4, 40, true)}
  local function soon() for _ = 1, 2 do T.set("doorAt", 0, "=estate") T.need("E", "=estate").tick(vh.ticks()) T.wait(60) end end      -- it looks at the doors every 0.8 s: twice, at once
  stand(h, 5) soon()
  T.ok("a home for sale stays locked", w.doors[1].locked and not w.asked, tostring(w.asked))
  T.need("E", "=estate").view(h) soon()
  T.ok("open for a viewing: its own doors only", not w.doors[1].locked and not w.doors[2].locked and w.doors[3].locked and w.doors[4].locked, "")
  stand(FAR) soon()
  T.ok("locked again behind you", w.doors[1].locked and w.doors[2].locked, "")
  owned().capri = true T.need("doors").capri = {x = h.x + 3, y = h.y, z = h.z}
  stand(h, 5) soon()
  T.ok("your own open for you", not w.doors[1].locked and item("my:capri", "Real doors").right == "2", "")
  w.doors[1].locked = true soon()
  T.ok("also when a script of the game locks them again", not w.doors[1].locked, "")
  T.toggle("Real doors", false) soon()
  T.ok("switched off: as the game has them", w.doors[1].locked and w.doors[2].locked, "")
  T.toggle("Real doors", true) w.stuck = true w.asked = 0
  for _ = 1, 50 do T.set("doorAt", 0, "=estate") T.need("E", "=estate").tick(vh.ticks()) end      -- fifty looks, forty seconds of the game
  T.ok("one that will not open is left alone in the end", w.asked <= 82, w.asked .. " times asked")
  w.stuck = nil w.doors[1].locked = true w.asked = 0 T.fakeVh("doors_near", function() return nil end) soon()
  T.ok("another build of the game, without a list of doors: nothing is asked of any door", w.asked == 0 and w.doors[1].locked, w.asked .. " times asked")
end)

-- Homes with rooms to walk into (rooms.lua), and the tour that measures them.
load(vh.read_file("better-life/parts/home/rooms_test.lua") or vh.read_file("parts/home/rooms_test.lua") or vh.read_file("rooms_test.lua"), "=rooms_test.lua")()(T, {start = start, panelCase = panelCase, stand = stand, owned = owned, use = use, settled = settled, phone = function(path) return (T.phone("estate", path)) end, w = function() return w end})
-- Furniture you place yourself (decor.lua, decor_edit.lua, decor_share.lua), with its two cases for the game.
load(vh.read_file("better-life/parts/home/decor_test.lua") or vh.read_file("parts/home/decor_test.lua") or vh.read_file("decor_test.lua"), "=decor_test.lua")()(T, {start = start, stand = stand, owned = owned, HOMES = HOMES})

panelCase("the game's own list of doors", function()             -- read only, at the place where the test runs
  local p = vh.native(COORDS, vh.native("PLAYER::PLAYER_PED_ID"), true)
  local list = vh.doors_near and vh.doors_near(p.x, p.y, p.z, 100)
  T.game("it can be read", list ~= nil, list and #list .. " doors within 100 m" or "no list")
  for i = 1, math.min(5, list and #list or 0) do
    local d = list[i]
    T.value("door " .. i, string.format("%016X at %.1f %.1f %.1f, %.0f m, locked %s, lockable %s, open %.2f", d.id, d.x, d.y, d.z, d.far, d.locked, d.lockable, d.open))
  end
end)

panelCase("stars in your own home", function()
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

-- Lying low: wanted, and behind your own door. An officer is a stand-in with a model name; who sees you is w.sight.
local function hiding(kind)                                  -- at capri with two stars, in the house; kind "door": before it
  start(true)
  local h, S, Q, L = pick("capri"), T.need("S", "=low"), T.need("P", "=low"), T.need("L", "=low")
  owned().capri = true T.need("doors").capri = {x = h.x, y = h.y, z = h.z}
  local got = {h = h, L = L, S = S, made = {}, sent = {}}
  local cop = vh.spawn_ped(vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00"), S.pos(S.me()), 0)      -- somebody who stands in for the officer; their place is made up, too
  T.later(function() if cop then vh.delete(cop) end end)
  T.fakeVh("nearby_people", function() return w.officer and cop and {cop} or {} end)
  T.fakeVh("model_key", function() return 77 end)
  T.fakeVh("model_name", function(k) if k == 77 then return "s_m_x_ca_policeambient_00" end end)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return w.officer or false end)
  T.fake("PED::IS_PED_SHOOTING", function() return w.shot or false end)
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", function() return w.most end)
  T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(v) w.most = v w.wanted = math.min(w.wanted or 0, v) end)
  T.fake("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", function(_, v) w.raised = v w.wanted = math.min(v, w.most) end)
  T.keep(S) T.keep(Q)
  S.engaged = function() end
  S.alive = function(e) return tostring(e) ~= tostring(cop) or not w.officerDead end S.there = function() return true end
  Q.stands = function(_, kind_, o) local q = {ped = cop, o = o, kind = kind_} got.made[#got.made + 1] = q return q end
  S.leave = function(q, _, how) q.over = true got.sent[#got.sent + 1] = how end
  w.most = 5
  T.toggle("Lie low", true) T.slide("Lie low: time for each star", 30) cfg.low_time = 4      -- four seconds, a tenth of a night
  L.forget()
  T.later(function() L.forget() cfg.low = false end)
  stand(h, 4) w.inside = 0 w.wanted = 2 T.wait(900) T.mark()      -- the stars came with you
  w.inside = kind == "door" and 0 or 7
  return got
end

T.case("lying low at home", function()
  local g = hiding() local L = g.L
  T.ok("whoever only runs in does not hide yet", L.state() == nil, L.text())
  T.till(9000, function() return L.state() ~= nil end)
  T.ok("nobody saw it: the time begins at once", L.state() and L.state().kind == "home" and not L.state().visit and T.told("Nobody saw you go in"), T.notices())
  T.ok("the page says how long", T.says("Lying low"):find("next star in 0:0", 1, true) ~= nil, T.says("Lying low"))
  T.till(9000, function() return w.wanted < 2 end)
  T.ok("one star goes, one stays, and none is given anew", w.wanted == 1 and w.raised == nil and T.told("one star less"), w.wanted .. "; " .. T.notices())
  T.ok("Police Supremacy knows that it is no new star", T.sent("police_called") == 1, "")
  T.ok("the most possible is held for a moment", w.most == 1, w.most) T.wait(1000)
  T.ok("and the house clears no stars of its own meanwhile", w.wanted == 1, w.wanted)
  T.wait(2500) T.ok("then it is as before", w.most == 5, w.most)
  T.till(9000, function() return w.wanted == 0 end) T.wait(700)
  T.ok("the last one goes too", w.wanted == 0 and L.state() == nil and T.told("stopped looking"), T.notices())
  T.ok("nobody came", #g.made == 0, #g.made)
  local k, v = T.sent("laid_low") T.ok("the police hear that you were gone for a while", k == 1 and v.from == "home" and v.hours == 12 and v.k ~= nil, k)
  L.forget() w.wanted, w.inside, w.most = 2, 0, 5 T.wait(500) w.inside = 7 T.till(9000, function() return L.state() ~= nil end) T.mark()
  w.wanted = 1 T.wait(600) T.till(9000, function() return w.wanted == 0 end) T.wait(100)
  T.ok("one star went some other way: nothing is forgotten", w.wanted == 0 and T.sent("laid_low") == 0, T.sent("laid_low"))
end)

T.case("what ends lying low", function()
  local g = hiding() local L = g.L
  local function again(n_) L.forget() w.wanted, w.shot, w.officer, w.inside, w.mission = n_ or 2, false, nil, 0, false stand(g.h, 4) T.wait(500) w.inside = 7 T.till(9000, function() return L.state() ~= nil end) T.mark() return L.state() ~= nil end
  T.ok("begins", again()) w.inside = 0 w.at.x = w.at.x + 60 T.wait(700) T.ok("leaving", L.state() == nil and T.told("you left") and w.wanted == 2, T.notices())
  T.ok("begins again", again()) w.shot = true T.wait(700) T.ok("a shot", L.state() == nil and T.told("a shot"), T.notices()) w.shot = false
  T.wait(6000) T.ok("and not at once again", L.state() == nil, "")
  T.ok("once more", again()) w.officer = true T.wait(1300) T.ok("seen at the window", L.state() == nil and T.told("an officer has seen you") and w.wanted == 2, T.notices())
  T.ok("and once more", again()) w.wanted = 3 T.wait(700) T.ok("new stars", L.state() == nil and T.told("new stars"), T.notices())
  T.ok("with three", again(3)) T.wait(1500) local left = L.state().left w.wanted = 2 T.wait(600)
  T.ok("somebody else takes one away: the next waits its whole time", L.state() and L.state().level == 2 and L.state().left > left and w.wanted == 2, L.text())
  T.ok("before a mission", again()) T.mark() w.mission = true T.wait(700) T.ok("a mission ends it without a word", L.state() == nil and w.wanted == 2 and T.notices() == "", T.notices())
  T.wait(6500) T.ok("and nothing begins in it", L.state() == nil and w.wanted == 2, w.wanted) w.mission = false
  T.ok("switch: before", again()) T.toggle("Lie low", false) T.wait(700) T.ok("switched off", L.state() == nil and L.text() == "off" and w.wanted == 2, L.text())
end)

T.case("somebody saw you go in", function()
  local g = hiding() local L = g.L
  local function seen() L.forget() g.made, g.sent = {}, {} w.wanted, w.officerDead = 2, false w.inside = 0 w.officer = true stand(g.h, 4) T.wait(700) w.officer = nil w.inside = 7 T.till(9000, function() return L.state() ~= nil end) T.mark() if L.state() then L.state().visit.due = 0 end T.till(3000, function() return #g.made > 0 end) T.wait(100) return g.made[1] end
  local q = seen() T.ok("an officer stands at the door first", q and q.kind == "officer" and q.o.text == "Talk to the officer" and T.told("somebody knocks"), T.notices())
  T.wait(5000) T.ok("no star goes before that is settled", w.wanted == 2 and T.says("Lying low") == "somebody comes to the door", T.says("Lying low"))
  luck(0, 1) q.o.on_use(q) T.wait(200) T.ok("they ask", T.talk() ~= nil or T.panel() ~= nil, "") T.answer("day") T.wait(300)
  T.ok("believed: they go", g.sent[1] == "walk" and T.told("believes you") and L.state() ~= nil, T.notices())
  T.till(9000, function() return w.wanted < 2 end) T.ok("and the first star goes", w.wanted == 1, w.wanted)
  q = seen() luck(0, 100) q.o.on_use(q) T.wait(200) T.answer("day") T.wait(300)
  T.ok("not believed: it is over here", g.sent[1] == "stay" and L.state() == nil and T.told("knows your face"), T.notices())
  T.wait(6500) T.ok("until the stars are gone", L.state() == nil and L.text() == "they know that place", L.text())
  q = seen() L.state().visit.till = 0 T.wait(700)
  T.ok("nobody opens: they go, and it takes twice as long", T.told("they go again") and L.state() and L.state().left > 6000, L.text())
  q = seen() q.o.on_use(q) T.wait(200) T.answer("shut") T.wait(300) T.ok("the door shut again: the same", T.told("nobody opens") and L.state() and L.state().left > 6000, T.notices())
  q = seen() w.officerDead = true T.wait(700) T.ok("an officer who dies at the door ends it", L.state() == nil and T.told("an officer lies at the door"), T.notices())
end)

T.case("other places to hide", function()
  local g = hiding("door") local L = g.L
  T.till(9000, function() return L.state() ~= nil end)
  T.ok("a home without a room: at its door, half as long again", L.state() and L.state().kind == "door" and L.state().left > 4000, L.text())
  L.forget() w.wanted, w.at, w.inside = 2, {x = FAR.x, y = FAR.y, z = FAR.z}, 9 T.till(9000, function() return L.state() ~= nil end)
  T.ok("a room where nobody is", L.state() and L.state().kind == "room", L.text())
  L.forget() w.inside = 0 T.wait(7000) T.ok("the street is no hiding place", L.state() == nil, L.text())
end)

panelCase("prices move", function()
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

panelCase("homes on the map", function()
  start()
  T.toggle("Homes for sale on the map", true)
  T.ok("four green markers", #T.need("marks") == 4, #T.need("marks") .. " markers")
  buy(2)
  T.toggle("Homes for sale on the map", false)
  T.ok("only your own", #T.need("marks") == 1, #T.need("marks") .. " markers")
  T.set("nextWorth", 0) T.mark() T.wait(1200)
  local _, h = T.sent("homes")
  T.ok("Economy hears what they are worth", type(h) == "table" and h.value == 6000, type(h) == "table" and tostring(h.value) or "nothing")
  T.ok("and the planner how many, and of what kind", h and h.count == 1 and h.kinds[HOMES[2].kind] == 1, vh.json.encode(h))
  T.mark() T.emit("places_ask", {}) T.wait(200)
  local _, p = T.sent("places")
  T.ok("Map markers gets them all", type(p) == "table" and #p.list == 4 and p.list[1].name == HOMES[2].name and p.list[2].name:find("For sale: ", 1, true) == 1, type(p) == "table" and #p.list .. " places" or "nothing")
  T.mark() T.emit("day_ask", {peek = true}) T.wait(200)
  local _, d = T.sent("day_line")
  T.ok("one line for the overview", type(d) == "table" and d.from == "Homes" and d.text == "1", type(d) == "table" and d.text or "nothing")
end)

panelCase("a spot of your own", function()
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

panelCase("furniture and what a home is worth", function()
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

panelCase("kitchen, cabinet and shower", function()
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
  T.press("Open the medicine cabinet") T.till(4000, function() return T.bag(PAINKILLERS) > pills end) T.wait(200)
  T.ok("two Gauze and one pack of Painkillers", T.bag(GAUZE) == gauze + 2 and T.bag(PAINKILLERS) == pills + 1 and T.sent("medicine") == 1, T.bag(GAUZE) .. " and " .. T.bag(PAINKILLERS))
  T.press("Open the medicine cabinet") T.wait(800)
  T.ok("once a day too", T.bag(GAUZE) == gauze + 2, T.bag(GAUZE) .. "")
  w.minute = w.minute + 1440 T.mark()
  T.press("Eat at home") T.wait(200)
  T.ok("the next day again", T.sent("fed") == 1, T.sent("fed") .. " meals")
  T.mark() T.press("Take a shower") T.wait(1000)
  local dark = w.dark
  T.till(4000, function() return w.dark == 0 end) T.wait(200)
  T.ok("a shower: dark, clean, light again", dark == 1 and w.dark == 0 and T.sent("washed") == 1 and T.called("PED::CLEAR_PED_BLOOD_DAMAGE") == 1 and T.called("PED::CLEAR_PED_ENV_DIRT") == 1, T.effects())
  w.wanted = 1 T.mark() T.press("Take a shower") T.wait(300)
  T.ok("not with the police outside", T.told("police") and T.sent("washed") == 0, T.notices())
end)

panelCase("the safe", function()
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

panelCase("burglars", function()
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
  T.ok("a chance of 2 %, when it is set so: not every day", T.need("safe") == 1000, "$" .. T.need("safe"))
  luck(.5, 1) T.slide("Burglars, chance a day", 0) aDay()
  T.ok("0 %: never", T.need("safe") == 1000, "$" .. T.need("safe"))
  T.slide("Burglars, chance a day", 20)
  stand(HOMES[1]) T.press("Alarm ($1500)") stand(FAR) aDay()
  T.ok("an alarm keeps them away", T.need("safe") == 1000, "$" .. T.need("safe"))
end)

panelCase("a dog at home", function()                            -- the mod Pet dog says "dog_home" {on}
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

panelCase("rent", function()
  start() buy(1) buy(2) buy(4)
  T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 2)
  T.purse(0) T.set("rentTotal", 0)
  T.set("rentLived", 1) stand(FAR) w.minute = w.minute + 1440 - 60 T.need("rentStep")()    -- 11:00 of the next day
  T.ok("before noon nothing comes", T.purse() == 0, "$" .. T.purse())
  w.minute = w.minute + 60 T.mark() T.till(9000, function() return T.purse() > 0 end)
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

panelCase("going home", function()
  start()
  T.mark() T.press("Go home (nearest of mine)") T.wait(300)
  T.ok("no home yet", T.told("no home yet") and w.went == nil, T.notices())
  buy(1) T.purse(1000)
  stand(HOMES[1], 12000)
  T.toggle("Going home is a taxi ride", false)
  local before = w.minute
  T.mark() T.press("Go home (nearest of mine)") T.till(1000, function() return T.sent("going_home") == 1 end)
  T.ok("whoever is with you hears it before the dark", select(2, T.sent("going_home")).how == "home" and w.dark ~= 1 and w.went == nil, tostring(w.dark))
  T.till(3000, function() return w.dark == 1 end)
  local dark = w.dark
  T.till(9000, function() return not T.need("busy") end)
  T.ok("free and at once: dark, at the door, light again", dark == 1 and w.dark == 0 and w.went ~= nil and math.abs(w.went.x - HOMES[1].x) < .01 and T.purse() == 1000 and w.minute == before, "paid $" .. 1000 - T.purse())
  T.toggle("Going home is a taxi ride", true)
  T.press("Go home (nearest of mine)") T.wait(100) T.till(3000, function() return not T.need("busy") end)
  T.ok("a taxi for 12 km: $120 and some time", T.purse() == 880 and w.minute > before, "paid $" .. 1000 - T.purse() .. ", " .. w.minute - before .. " minutes")
  stand(HOMES[1], 30000) T.purse(1000) T.press("Go home (nearest of mine)") T.wait(100) T.till(3000, function() return not T.need("busy") end)
  T.ok("at most $200", T.purse() == 800, "paid $" .. 1000 - T.purse())
  stand(HOMES[1], 150) T.purse(1000) T.press("Go home (nearest of mine)") T.wait(100) T.till(3000, function() return not T.need("busy") end)
  T.ok("150 m: at least $5", T.purse() == 995, "paid $" .. 1000 - T.purse())
  stand(HOMES[1], 30000)
  T.purse(10) w.went = nil T.mark() T.press("Go home (nearest of mine)") T.wait(500)
  T.ok("no money, no taxi", T.told("no taxi") and w.went == nil, T.notices())
  T.purse(1000) w.phone = 1 T.mark() T.press("Go home (nearest of mine)") T.wait(800)
  T.ok("the phone first", T.told("put your phone away") and w.went == nil and T.purse() == 1000, T.notices())
  w.phone, w.holds = -1, 0 T.till(3500, function() return w.went ~= nil and w.holds == 1 and w.held == false and w.dark == 0 end) T.wait(300)
  do
    local was = w.went w.went = nil w.phone = 1 T.purse(1000) T.mark() T.press("Go home (nearest of mine)") T.wait(500) w.phone, w.mission = -1, true T.till(3500, function() return not T.need("busy") end)
    T.ok("a mission began while it waited for the phone: you stay", w.went == nil and T.purse() == 1000 and T.told("not in a mission"), T.notices()) w.mission = false
    w.phone = 1 T.mark() T.press("Go home (nearest of mine)") T.wait(500) w.phone = -1 T.emit("custody", {on = true}) T.till(3500, function() return not T.need("busy") end) T.wait(300)
    T.ok("or a cell", w.went == nil and T.purse() == 1000 and T.told("while the police hold you"), T.notices()) T.emit("custody", {on = false}) T.wait(60) w.went, w.holds, w.held = was, 1, false
  end
  T.ok("then it goes, held until the ground is there", w.went ~= nil and w.holds == 1 and w.held == false, w.holds .. " held")
  w.went = nil w.car = true T.mark() T.press("Go home (nearest of mine)") T.wait(500)
  T.ok("not from the car", T.told("get out") and w.went == nil, T.notices()) w.car = nil
  w.wanted = 2 T.purse(1000) T.mark() T.press("Go home (nearest of mine)") T.wait(500)
  T.ok("not while wanted", T.told("police") and w.went == nil and T.purse() == 1000, T.notices())
end)

panelCase("how long you sleep", function()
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

panelCase("where you sleep", function()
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
  T.ok("and your company hears it", T.sent("going_home") >= 1 and select(2, T.sent("going_home")).how == "sleep")
  T.till(12000, function() return not T.need("busy") end)
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", nil)                    -- should the game not do it
  local from = w.minute % 1440
  night()
  T.ok("the clock moves in any case", w.minute % 1440 == (from + 480) % 1440, clock())
end)

T.case("the bed of your camper van", function()
  start() quick() T.keep(bed) bed.lie, bed.report = true, false
  T.later(function() T.set("van", nil) end)
  T.emit("camper_sleep", {from = "camper"}) T.wait(300) T.ok("not without a van beside you", T.sent("slept") == 0)
  T.emit("camper_near", {from = "camper", x = w.at.x + 2, y = w.at.y, good = 0.9}) T.wait(60) T.mark() T.emit("camper_sleep", {from = "camper"})
  T.till(12000, function() return T.sent("slept") > 0 and not T.need("busy") end) T.wait(200)
  local _, s = T.sent("slept") T.ok("the same sleep, in the van", s and s.place == "camper" and s.good == 0.9 and T.told("in your camper van"), T.notices())
  T.set("van", nil) local r = night() T.ok("without it: the street", r and r.place == "street", r and r.place)
end)

panelCase("sleep heals", function()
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

panelCase("when you can't sleep", function()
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
  for _, c in ipairs({{"at work", "job_on", {from = "taxi", id = "fare", on = true}, {from = "taxi", id = "fare", on = false}, "finish the job"},
                      {"on the ground", "lies_down", {down = true}, {down = false}, "lie on the ground"},
                      {"led away by officers", "own_arrest_state", {state = "led"}, {state = "over"}, "police hold you"}}) do
    T.emit(c[2], c[3]) T.wait(60) T.mark() T.press("Sleep now") T.wait(300)
    T.ok("not " .. c[1], T.told(c[5]) and not T.need("busy") and T.sent("slept") == 0, T.notices()) T.emit(c[2], c[4]) T.wait(60)
  end
  w.dead = true T.press("Sleep now") T.wait(300)
  T.ok("not when dead", not T.need("busy"), tostring(T.need("busy")))
end)

panelCase("a rough night in the street", function()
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

-- Waiting (wait.lua). The clock belongs to the test: it moves only where the mod moves it, or where a case says so.
local V = T.need("estate").wait
local function waiting(minute)                               -- noon in the street, nobody round, nothing in the way
  start()
  w.health, w.year = 150, 2026
  if minute then w.minute = 10 * 1440 + minute end
  T.set("lastMinute", nil)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 0)
  T.fake("ENTITY::IS_ENTITY_IN_AIR", function() return w.air or false end)
  T.fake("PED::IS_PED_FALLING", false)
  T.fake("PED::IS_PED_SWIMMING", function() return w.swims or false end)
  T.fake("PED::IS_PED_SHOOTING", function() return w.shoots or false end)
  T.fake("PED::IS_PED_IN_MELEE_COMBAT", false)
  T.fakeVh("paused", function() return w.paused or false end)
  local dates = T.need("dates", "=wait") for k in pairs(dates) do dates[k] = nil end
  T.set("lent", -1e9, "=wait")
  T.later(function() V.stop(false) for k in pairs(dates) do dates[k] = nil end end)
  T.mark()
end
local function row(page, text) for _, i in ipairs(page) do if i.text == text then return i end end error("no row " .. text, 2) end
local function through(ms) return T.till(ms or 60000, function() return not V.running() end) end

windowCase("waiting: the clock runs on, you stay", function()
  waiting()
  T.key("Wait, or stop waiting") T.wait(200)
  T.ok("the key opens the window", T.screen() == "wait" or tostring(T.screen()):find("wait", 1, true) ~= nil, tostring(T.screen()))
  local page = T.screen("wait")
  T.ok("four times and four hours of the day, no date is known", row(page, "15 minutes").right == "12:15" and row(page, "6 hours").right == "18:00" and row(page, "Until morning").right == "07:00" and row(page, "Until noon").right == "12:00" and row(page, "Until midnight").right == "00:00" and #page == 8, #page .. " rows")
  T.shot("wait-window")
  T.key("Wait, or stop waiting") T.wait(200) T.ok("the same key closes it", T.screen() == nil, tostring(T.screen()))
  T.key("Wait, or stop waiting") T.wait(200) T.mark()
  T.set("awake", 100)
  row(T.screen("wait"), "1 hour").on(0) T.wait(200)
  T.ok("the window goes, the clock begins to run", T.screen() == nil and V.running() and T.says("Waiting until") == "13:00", T.says("Waiting until"))
  local first = w.minute T.wait(1500) T.shot("wait-line")
  T.ok("in small steps, in front of your eyes", w.minute > first and w.minute < 10 * 1440 + 13 * 60, clock())
  through()
  T.ok("it stops at the hour you chose", clock() == "13:00" and T.told("You waited, it is 13:00"), clock() .. ", " .. T.notices())
  T.ok("it is no sleep: no rest, no health, an hour longer awake", T.sent("slept") == 0 and w.health == 150 and T.need("awake") == 160 and w.dark == 0 and not w.holds, "awake " .. T.need("awake"))
  local c, v = T.sent("waiting") T.ok("the others hear it, and that it is over", c >= 2 and v.on == false and v.left == 0, vh.json.encode(v))
  T.ok("the clock went by the same way as in a sleep", T.called("CLOCK::ADD_TO_CLOCK_TIME") > 1 and T.called("CLOCK::SET_CLOCK_TIME") == 0, "")
  T.ok("and you can sleep, shower and go home again", T.need("busy") == false, "")
end)

windowCase("waiting: never more at once than the others believe", function()
  waiting(23 * 60 + 50)
  local most, at, sum = 0, nil, 0                    -- all that one tick adds: a look from outside may see two ticks at once
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", function(h, m)
    w.minute = w.minute + h * 60 + m
    if at ~= vh.ticks() then at, sum = vh.ticks(), 0 end
    sum = sum + h * 60 + m most = math.max(most, sum)
  end)
  T.ok("until morning", V.start(430) == true, "")
  through()
  T.ok("at most eight minutes a step: Needs counts them as lived", most >= 1 and most <= 8, most .. " minutes")
  T.ok("past midnight into the next day", w.minute == 11 * 1440 + 7 * 60, clock() .. " of the day " .. w.minute // 1440)
  T.ok("a wait of a whole day takes less than a minute, a short one some seconds", V.rate(1440) == 40 and V.rate(15) == 5 and V.rate(60) == 10, V.rate(1440))
  T.fake("CLOCK::ADD_TO_CLOCK_TIME", function() end)                      -- the old way, as a sleep has it
  w.minute = 10 * 1440 + 12 * 60 V.start(60) through()
  T.ok("where ADD_TO_CLOCK_TIME does nothing the time is set", clock() == "13:00", clock())
end)

windowCase("waiting: what does not let you", function()
  waiting()
  local function no(what, text) T.mark() T.key("Wait, or stop waiting") T.wait(100) T.ok("not " .. what, T.told(text) and T.screen() == nil and not V.running(), T.notices()) end
  w.wanted = 1 no("while wanted", "police") w.wanted = 0
  w.mission = true no("in a mission", "mission") w.mission = nil
  w.car, w.ms = true, 5 no("while driving", "Stop the vehicle first") w.ms = 0
  w.air = true no("in a plane in the air", "Not in the air") w.car = nil no("while falling", "Not in the air") w.air = nil
  w.swims = true no("while swimming", "Not in the water") w.swims = nil
  w.shoots = true no("while shooting", "Not in a fight") w.shoots = nil
  w.people, w.fight = {vh.native("PLAYER::PLAYER_PED_ID")}, true no("while somebody fights you", "Not in a fight") w.people, w.fight = nil, nil
  w.dead = true no("while you are dead", "down") w.dead = nil
  T.set("cell", true) no("in a cell", "police hold you") T.set("cell", false)
  T.emit("mode_on", {from = "zombies", on = true}) T.wait(50) no("while another mode has the clock", "another mode has the clock") T.emit("mode_on", {from = "zombies", on = false}) T.wait(50)
  T.emit("job_on", {from = "courier", id = "x", on = true}) T.wait(50) no("while a job runs", "Not while a job runs") T.emit("job_on", {from = "courier", id = "x", on = false}) T.wait(50)
  w.car = true T.ok("in a parked car it goes", V.start(15) == true, "") through() T.ok("and arrives", clock() == "12:15", clock())
  T.ok("not for nothing, and not for more than a day", V.start(0) == false and V.start(1441) == false, "")
end)

windowCase("waiting: what ends it", function()
  waiting()
  local function ends(what, make, text)
    w.minute = 10 * 1440 + 12 * 60 T.mark()
    if V.start(360) ~= true then return T.ok(what, false, "it did not begin: " .. tostring(select(2, V.start(360)))) end
    T.wait(700) local on = V.running() make() T.till(2000, function() return not V.running() end)
    local at = w.minute T.wait(600)
    local _, v = T.sent("waiting")
    T.ok(what, on and not V.running() and w.minute == at and w.minute > 10 * 1440 + 12 * 60 and w.minute < 10 * 1440 + 18 * 60 and (not text or T.told(text)) and v.on == false and T.need("busy") == false, clock() .. ", " .. T.notices())
  end
  ends("the same key", function() T.key("Wait, or stop waiting") end, "Stopped waiting, it is 12:")
  ends("a step away", function() w.at.x = w.at.x + 3 end, "Stopped waiting, it is")
  ends("stars", function() w.wanted = 1 end, "police") w.wanted = 0
  ends("a hurt", function() w.health = 140 end, "you were hurt")
  ends("a mission", function() w.mission = true end, "mission") w.mission = nil
  ends("somebody who fights you", function() w.people, w.fight = {vh.native("PLAYER::PLAYER_PED_ID")}, true end, "Not in a fight") w.people, w.fight = nil, nil
  w.car = true ends("a car that drives off", function() w.ms = 5 end, "Stop the vehicle first") w.car, w.ms = nil, 0
  T.mark() V.start(360) T.wait(500) w.minute = w.minute + 200 T.till(2000, function() return not V.running() end)
  T.ok("somebody else sets the clock", not V.running() and T.told("something else has set the clock"), T.notices())
  T.mark() w.minute = 10 * 1440 + 12 * 60 V.start(360) T.wait(500) T.emit("player_spawned", {}) T.wait(200) T.ok("a load, without a word", not V.running() and not T.told("Stopped"), T.notices())
  w.minute = 10 * 1440 + 12 * 60 V.start(360) T.wait(500) w.paused = true T.wait(300) local at = w.minute T.wait(1500) T.ok("the pause menu holds it", V.running() and w.minute == at, clock()) w.paused = nil T.wait(600) T.ok("and it goes on behind it", V.running() and w.minute > at, clock())
end)

windowCase("waiting: until the next date, and on the phone", function()
  waiting()
  local day = T.need("estate").stage.day()
  T.emit("date_add", {from = "friends", id = "late", title = "Fishing", day = day + 3, hour = 9})
  T.emit("date_add", {from = "friends", id = "soon", title = "Dinner with Mia", day = day, hour = 19.5}) T.wait(100)
  local r = row(T.screen("wait"), "Until the next date") T.ok("the nearest one, by its name", r.sub == "Dinner with Mia" and r.right == "19:30" and not r.why, tostring(r.right))
  T.shot("wait-date")
  T.emit("date_add", {from = "friends", id = "soon", title = "Dinner with Mia", day = day, hour = 19.5, at = {x = w.at.x + 900, y = w.at.y, z = 0}}) T.wait(100)
  r = row(T.screen("wait"), "Until an hour before the next date") T.ok("one with a place: an hour for the way", r.right == "18:30", tostring(r.right))
  if vh.has("phone_app") then
    local page = T.phone("wait", "")
    T.ok("the same page on the phone", row(page, "Until an hour before the next date").right == "18:30" and row(page, "3 hours").right == "15:00", "")
    row(page, "Until an hour before the next date").on(0) T.wait(300)
    local now = T.phone("wait", "") T.ok("it says that you wait, and stops it", V.running() and row(now, "Stop waiting").kind == "button", tostring(V.till()))
    through() T.ok("there", clock() == "18:30", clock())
    T.toggle("Wait: an app on my phone", false) T.ok("the app can go", pcall(T.phone, "wait", "") == false, "") T.toggle("Wait: an app on my phone", true)
  end
  T.emit("date_drop", {from = "friends", id = "soon"}) T.wait(100)
  r = row(T.screen("wait"), "Until the next date") T.ok("called off: the one after it, too far away", r.sub == "Fishing" and r.why == "More than a day away", tostring(r.why))
end)

windowCase("waiting: rent on its day, and no money out of nothing", function()
  waiting(11 * 60 + 30) buy(1) stand(HOMES[1], 12000) T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 10)
  T.set("rentDay", w.minute // 1440 - 1) T.set("rentLived", 1) T.purse(0) T.mark()
  T.ok("an hour over noon", V.start(180) == true, "") T.till(20000, function() return T.need("rentDay") == w.minute // 1440 end)
  T.wait(5200) through()
  local once = T.purse()
  T.ok("the rent comes in while you wait", once > 0 and T.need("rentLived") < .1, "$" .. once)
  V.start(1440) through(90000) T.wait(5200)
  T.ok("a day waited through is no day of play: hardly any rent", T.need("rentDay") == w.minute // 1440 and T.purse() - once <= once * .05 + 1, "$" .. T.purse() - once .. " after $" .. once)
end)

T.case("in the game: waiting an hour", function()            -- the real clock, where you stand; it is set back at the end
  local why = V.why(true)
  if T.need("busy") or V.running() or why then return T.ok("you stand somewhere quiet, with nothing in the way", false, tostring(why)) end
  local function real() return vh.native("CLOCK::GET_CLOCK_HOURS") * 60 + vh.native("CLOCK::GET_CLOCK_MINUTES") end
  local at, ticks, most, last = real(), vh.ticks(), 0, real()
  T.later(function() V.stop(false) vh.native("CLOCK::SET_CLOCK_TIME", at // 60, at % 60, 0, false) end)
  T.ok("it begins", V.start(60) == true, tostring(why))
  T.wait(2500) T.shot("wait-in-the-game") last = real()
  while V.running() and vh.ticks() - ticks < 20000 do T.wait(50) most, last = math.max(most, (real() - last) % 1440), real() end
  local went = (real() - at) % 1440
  T.ok("an hour later, to the minute", not V.running() and went >= 60 and went <= 62, went .. " minutes in " .. (vh.ticks() - ticks) .. " ms")
  T.ok("in small steps", most <= 12, most .. " minutes at the most")
  T.value("waiting: minutes at once", most)
end)

panelCase("up too long", function()
  start() quick()
  T.toggle("Morning report", false) T.toggle("Tell me when I have been up too long", true)
  local function pass(minutes) for _ = 1, minutes // 20 do w.minute = w.minute + 20 T.need("E", "=estate").up() end end
  T.set("awake", 17 * 60 + 35) T.wait(4100) T.mark() w.minute = w.minute + 20 T.wait(4100)      -- the clock of the mod itself, once
  T.ok("under 18 hours: no word", T.notices() == "" and T.says("Awake for") == "17 hours", T.says("Awake for"))
  pass(20)
  T.ok("18 hours: time to sleep", T.told("you have been up for 18 hours"), T.notices())
  T.mark() pass(20)
  T.ok("said once", T.notices() == "", T.notices())
  stand(HOMES[1]) buy(1) T.choose("How long", "8 hours") night()
  T.ok("a good night puts it right", T.says("Awake for") == "0 hours", T.says("Awake for"))
  T.toggle("Tell me when I have been up too long", false)
  pass(20) T.set("awake", 17 * 60 + 55) T.mark() pass(20)
  T.ok("switched off: no word", T.need("awake") >= 18 * 60 and T.notices() == "", T.notices())
end)

panelCase("the morning report", function()
  start() quick() buy(1)
  T.toggle("Morning report", true) T.choose("How long", "8 hours")
  T.set("rentTotal", 300) T.set("rentBefore", 180) local peeked = false
  local id = vh.on("day_ask", function(_, v) if not (type(v) == "table" and v.peek) then vh.emit("day_line", {from = "Money", text = "open bills $42"}) peeked = true vh.emit("day_ask", {peek = true}) end end)
  T.later(function() vh.off(id) end)
  night()
  T.till(3000, function() return T.told("Money") end)
  T.ok("the others' lines and your rent", T.told("Money: open bills $42") and T.told("rent since last time $120"), T.notices())
  T.ok("the overview asked in the meantime: the rent is still there", peeked, "")
  T.ok("the page keeps it", T.says("Money") == "open bills $42" and T.says("Body") == "-", T.says("Homes"))
  id = vh.on("day_ask", function() vh.emit("day_line", {from = "Court", text = "a hearing on Friday"}) vh.emit("day_line", {from = "Aaa", text = ("x"):rep(400)}) end) T.later(function() vh.off(id) end)
  T.toggle("Three ideas for the day", false) night() T.till(4000, function() return T.told("Money") end) T.toggle("Three ideas for the day", true)
  T.ok("whoever has something to say is read, too", T.told("Court: a hearing on Friday") and T.says("Everything else"):find("Court: a hearing", 1, true) ~= nil and #T.get("report").Aaa <= 160, T.notices())
  T.toggle("Morning report", false)
  night() T.wait(2000)
  T.ok("switched off: no report", not T.told("Good morning"), T.notices())   -- the page of Better Life may ask as well
end)

panelCase("on the phone and in the browser", function()
  start()
  local function heard(ask, answer) T.mark() T.emit(ask, {}) T.wait(200) local n, v = T.sent(answer) return n, v end
  T.ok("no home, nobody to call", heard("contacts_ask", "contacts") == 0, "")
  T.toggle("Going home is a taxi ride", true) buy(1)
  local n, c = heard("contacts_ask", "contacts") T.ok("a taxi home", n == 1 and c.list[1].name == "Taxi home" and c.list[1].acts[1].right == "$1 per 100 m", n .. " times")
  T.ok("it asks first, with the fare", tostring(c.list[1].acts[1].confirm):find("$1 per 100 m, at least $5 and at most $200", 1, true) ~= nil, tostring(c.list[1].acts[1].confirm))
  stand(HOMES[1], 12000) T.purse(1000)
  T.emit("contact_call", {from = "friends", act = "home"}) T.wait(300) T.ok("another number is not ours", T.purse() == 1000 and not w.went, "$" .. T.purse())
  T.emit("contact_call", {from = "home", id = "taxi", act = "home"}) T.wait(300) T.ok("you are on the way", select(2, heard("contacts_ask", "contacts")).list[1].acts[1].why == "You are on the way", "")
  T.emit("contact_call", {from = "home", id = "taxi", act = "home"}) T.till(6000, function() return w.went and w.dark == 0 end) T.wait(300) T.ok("one ride: $120, at your door", T.purse() == 880 and w.went and math.abs(w.went.x - HOMES[1].x) < .01 and w.dark == 0, "paid $" .. 1000 - T.purse())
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

panelCase("ten days with a tenant", function()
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

panelCase("a repair, a reminder, notice and the court", function()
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

panelCase("the neighbours", function()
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

local function doorstep()                                     -- the people at the door are stand-ins
  local s, made = T.need("S", "=people"), {}
  local person, leave, free, look = s.person, s.leave, s.free, T.get("look", "=people")
  s.person = function(o) made[#made + 1] = {ped = vh.native("PLAYER::PLAYER_PED_ID"), gone = o.gone, o = o} return made[#made] end
  s.free = function() return true end
  T.set("look", function() return 1 end, "=people") T.later(function() s.person, s.leave, s.free = person, leave, free Q.door = nil end)
  return made, Q.doorstep
end
panelCase("a neighbour asks for something", function()
  start() clockworks() buy(1) T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 0) stand(HOMES[1]) local _, D = doorstep()
  local k = HOMES[1].id local name = Q.neighbour(k, 1) local q = {ped = vh.native("PLAYER::PLAYER_PED_ID")} local street, life = T.need("street", "=people"), T.need("life", "=doorstep") street[k] = {a = 50, b = 50} life[k .. "#1"] = {n = 0}
  local function mood() return select(2, Q.neighbour(k, 1)) end
  luck(.5, 5) T.purse(200) T.ok("they ask for money", D.talk(q, HOMES[1], 1, name, 50) == true and T.panel() and T.panel().text:find("lend me", 1, true) ~= nil, T.panel() and T.panel().text) T.mark() T.answer("yes") T.wait(80)
  T.ok("lent: $40, and they like you more", T.purse() == 160 and mood() == 60, "$" .. T.purse() .. ", " .. mood())
  days(k, 2) T.ok("two days later it is back", T.purse() == 200, "$" .. T.purse())
  T.ok("the plants", D.talk(q, HOMES[1], 1, name, 50) == true and T.panel().text:find("plants", 1, true) ~= nil, T.panel() and T.panel().text) T.answer("yes") T.wait(80)
  D.visit(HOMES[1]) local before = mood() T.mark() days(k, 3) T.ok("watered: a letter, and a better friend", mood() > before and T.sent("mail") >= 1, before .. " -> " .. mood())
  life[k .. "#1"] = {ask = {id = "plants", till = 0}} before = mood() D.day() T.ok("forgotten: the cactus, too", mood() == before - 12, before .. " -> " .. mood())
  street[k] = {a = 20, b = 50} life[k .. "#1"] = {ask = {id = "lend", till = 0, sum = 40}} T.mark() for _ = 1, 8 do street[k].a = 20 days(k, 1) end T.ok("a loan that never comes back: they say so, once, and it ends", life[k .. "#1"].ask == nil and T.sent("mail") == 2, T.sent("mail"))
  street[k] = {a = 80, b = 50} T.mark() T.ok("whoever likes you brings soup", D.talk(q, HOMES[1], 1, name, 80) == true and T.panel().text:find("soup", 1, true) ~= nil) T.answer("yes") T.wait(80) T.ok("it feeds you", T.sent("fed") == 1)
  T.mark() T.emit("vouch_ask", {id = "v1", ["for"] = "a permit", n = 1}) T.wait(120) local _, v = T.sent("vouch") T.ok("and gives their word for you", v and v.id == "v1" and v.list[1].name == name and v.list[1].trust >= 70, v and #v.list)
  T.emit("verdict", {id = "x", result = "prison"}) T.wait(80) T.mark() T.emit("vouch_ask", {id = "v2"}) T.wait(120) T.ok("after a prison sentence nobody does", T.sent("vouch") == 0, T.sent("vouch"))
  T.fakeVh("model_name", function(key) return key == 1 and "a_f_y_test_01" or "a_m_y_test_01" end) T.fakeVh("model_key", function(p) return p == "her" and 1 or 2 end) T.set("vh", setmetatable({native = function() return true end}, {__index = T.need("vh", "=doorstep")}), "=doorstep") T.fakeVh("story_person", function() return false end) local s = T.need("S", "=people") local alive = s.alive s.alive = function() return true end T.later(function() s.alive = alive end)
  local real = getmetatable(T.need("vh", "=doorstep")).__index T.later(function() T.set("vh", real, "=doorstep") end) w.people = {"him", "her"} life[k .. "#1"] = nil T.ok("the face fits the name, and stays", D.face(k, 1, "Rosa Boone") == 1 and life[k .. "#1"].model == "0x1", life[k .. "#1"] and life[k .. "#1"].model) w.people = {}
end)
panelCase("the builders at the door", function()
  start() clockworks() buy(1) stand(HOMES[1]) local made, D = doorstep() local s = T.need("S", "=people") local b = {firm = 1, till = s.day() + 3, days = 3}
  Q.door = nil D.builder(HOMES[1], b) T.ok("somebody of the firm stands there", #made == 1 and made[1].o.pose ~= nil, #made) T.purse(1000) made[1].o.on_use(made[1]) T.ok("four things to say", T.panel() and #T.panel().options == 4, T.panel() and #T.panel().options)
  T.answer("coffee") T.wait(60) T.ok("coffee: they are careful", b.coffee == true and T.purse() < 1000, "$" .. T.purse()) local had, till = T.purse(), b.till made[1].o.on_use(made[1]) T.answer("fast") T.wait(60) T.ok("money: a day less", b.till == till - 1 and T.purse() < had, till .. " -> " .. b.till)
  local stood local things, strike = s.things, s.strike s.things = function(l) stood = l local me = vh.native("PLAYER::PLAYER_PED_ID") return {me, me, me, me, me} end s.strike = function(set) if set then stood = nil end end T.fake("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", true) T.later(function() s.things, s.strike = things, strike end)
  local H = T.need("H", "=doorstep") local was = H.building H.building = function() return b end T.later(function() H.building = was end) D.tick(w.at) T.wait(60) T.ok("their things are off from the start", stood == nil) T.toggle("The builders' things I can see", true)
  D.tick(w.at) T.wait(60) T.ok("switched on: five things beside the door", stood and #stood == 5 and D.site() == 5, D.site()) H.building = function() end D.tick(w.at) T.ok("finished: gone", stood == nil and D.site() == 0) T.toggle("The builders' things I can see", false)
  local known = 0 for _, t in ipairs(D.SITE) do if vh.find_model(t[1]) then known = known + 1 end end T.value("things of the builders this game knows, of 5", known)
end)
panelCase("a night away from home, and one note in the morning", function()
  start() quick() T.toggle("Morning report", true) T.toggle("Nights away from home count", true) T.toggle("Three ideas for the day", true)
  local id = vh.on("day_ask", function(_, v) if type(v) == "table" and v.from == "home" then vh.emit("day_line", {from = "Money", text = "open bills $42"}) end end) T.later(function() vh.off(id) end)
  local free, open = Q.free, true Q.free = function() return open end T.later(function() Q.free = free end)
  local after = T.need("_ENV").vh.after T.fakeVh("after", function(ms, fn) return after(ms // 5, fn) end)
  T.set("awake", 1200) T.mark() T.emit("slept", {from = "shops", hours = 8, good = 1, place = "bed"}) T.wait(60) T.ok("the hotel bed counts", T.need("awake") == 0, T.need("awake"))
  T.till(6000, function() return T.told("Good morning") end) T.ok("and the same report", T.told("Money: open bills $42"), T.notices())
  T.set("awake", 1200) T.mark() T.emit("slept", {hours = 2, good = 1, place = "camp"}) T.wait(60) T.ok("two hours by the fire are no night", T.need("awake") == 1200, T.need("awake"))
  open = false T.emit("slept", {from = "outdoors", hours = 6, good = .8, place = "camp"}) T.wait(1300) T.ok("no report while you can't read it", not T.told("Good morning"), T.notices()) open = true T.till(3000, function() return T.told("Good morning") end) T.ok("then it comes", T.told("Money"), T.notices())
  T.toggle("Nights away from home count", false) T.set("awake", 1200) T.mark() T.emit("slept", {hours = 8, good = 1, place = "bed"}) T.wait(1300) T.ok("switched off: as before", T.need("awake") == 1200 and not T.told("Good morning"), T.need("awake")) T.toggle("Nights away from home count", true)
  -- Planner is on: its ideas stand in the report, ours stay away
  local ideas = vh.on("day_ask", function(_, v) if type(v) == "table" and v.ideas == true then vh.emit("day_line", {from = "Ideas", text = "Late parcel, Look in on Rosa"}) end end) T.later(function() vh.off(ideas) end)
  T.fakeVh("better", {running = function(p) return p == "planner" end})
  T.mark() T.emit("slept", {hours = 8, good = 1, place = "bed"}) T.till(6000, function() return T.told("Good morning") end) T.ok("the ideas of the Planner", T.told("Ideas: Late parcel, Look in on Rosa"), T.notices())
  T.fakeVh("better", nil)
  -- a night at home: the question carries the report. First as a panel, as with an older menu
  T.fakeVh("screen_open", function() return false end)
  buy(1) stand(HOMES[1]) local _, D = doorstep() T.need("done", "=doorstep").morning = nil w.minute = 11 * 1440 + 7 * 60
  T.mark() T.ok("one thing to read, not two", D.morning(HOMES[1], "Money: open bills $42", "Homes: 1") == true and T.panel() and T.panel().text:find("Money: open bills $42. How does the day begin?", 1, true) ~= nil, T.panel() and T.panel().text) T.shot("morning report") T.answer(nil, "closed")
end)

panelCase("one kitchen, and the bank takes the last home", function()
  start() clockworks() buy(2) stand(HOMES[2]) T.need("extras")[HOMES[2].id] = {kitchen = true}
  local needs, answer = true, {ok = true, what = "Omelette"} T.fakeVh("better", {running = function(p) return p == "needs" and needs end})
  local id = vh.on("larder_ask", function(_, v) if answer then vh.emit("larder", {id = v.id, ok = answer.ok, what = answer.what}) end end) T.later(function() vh.off(id) end)
  local function eats() w.minute = w.minute + 1440 T.set("rentLived", 1) T.need("rentStep")() T.mark() T.press("Eat at home") T.wait(100) return T.sent("fed") end
  local k, v = eats() T.ok("a meal out of the larder of Needs", k == 1 and v.what == "Omelette" and v.kind == "cooked" and T.sent("cooked") == 1 and T.told("from your own kitchen"), T.notices())
  answer = {ok = false} k, v = eats() T.ok("nothing there: toast", k == 1 and v.what == "toast" and v.food == .2 and T.told("fridge is empty"), T.notices())
  T.mark() T.press("Eat at home") T.wait(100) T.ok("the bread is gone, too", T.sent("fed") == 0 and T.told("bread is gone"), T.notices()) answer = {ok = true, what = "Rice and beans"} T.mark() T.press("Eat at home") T.wait(100) T.ok("but with groceries you cook the same day", T.sent("fed") == 1, T.notices())
  answer = nil T.mark() w.minute = w.minute + 1440 T.press("Eat at home") T.wait(100) T.ok("no answer yet", T.sent("fed") == 0) T.till(1500, function() return T.sent("fed") == 1 end) T.ok("nobody answers: as before", select(2, T.sent("fed")).what == "a warm meal at home")
  T.toggle("Cook from my larder", false) k = eats() T.ok("switched off: as before", k == 1 and T.sent("larder_ask") == 0) T.toggle("Cook from my larder", true) needs = false k = eats() T.ok("without Needs, too", k == 1 and T.sent("larder_ask") == 0)
  -- the bank
  stand(FAR) T.emit("sofa", {on = true, name = "Alma", x = 500, y = 600, z = 5, till = 9}) T.wait(60) T.toggle("Going home is a taxi ride", false)
  local H = T.need("H", "=estate") T.mark() H.taken(HOMES[2]) T.wait(60) k, v = T.sent("home_lost") T.ok("the last home is gone, and it is told", k == 1 and v.last == true and v.from == "home" and v.name ~= "" and not owned()[HOMES[2].id], vh.json.encode(v or {}))
  T.press("Go home (nearest of mine)") T.till(3000, function() return w.went ~= nil end) T.ok("Go home leads to the sofa", w.went and w.went.x == 500, w.went and w.went.x) T.till(3000, function() return not T.need("busy") end)
  w.at = {x = 505, y = 600, z = 5} T.ok("there it is a bed for the night", T.need("place")(vh.native("PLAYER::PLAYER_PED_ID")) == "sofa") T.emit("sofa", {on = false}) T.wait(60) T.ok("given back: the street again", T.need("place")(vh.native("PLAYER::PLAYER_PED_ID")) == "street")
end)

panelCase("how a day begins and ends at home", function()
  T.fakeVh("screen_open", function() return false end)      -- the panel; the window has a case of its own
  start() clockworks() buy(1) stand(HOMES[1]) local _, D = doorstep() local at = T.need("done", "=doorstep") at.morning, at.evening = nil, nil
  w.minute = 11 * 1440 + 7 * 60 T.mark() T.ok("a question after the night", D.morning(HOMES[1]) == true and T.panel() ~= nil, T.panel() and T.panel().title) T.shot("morning") T.answer("coffee") T.wait(60) T.ok("coffee", T.sent("fed") == 1 and T.sent("calm") == 1, T.sent("calm")) T.ok("once a day", D.morning(HOMES[1]) == false)
  T.mark() T.press("Spend the evening at home") T.ok("not in the morning", T.told("begins at six"), T.notices()) w.minute = 11 * 1440 + 23 * 60 T.need("rentStep")() T.need("street", "=people")[HOMES[1].id] = {a = 50, b = 50}      -- noon is over, so that nothing else moves them
  T.press("Spend the evening at home") T.ok("five ways to spend it", T.panel() and #T.panel().options == 5, T.panel() and #T.panel().options) T.mark() T.answer("music") T.wait(60) local _, m = Q.neighbour(HOMES[1].id, 1) T.ok("loud music late: good for you, not for them", T.sent("calm") == 1 and m == 40, m)
  T.mark() T.press("Spend the evening at home") T.ok("one evening a day", T.told("had your evening"), T.notices())
end)
windowCase("the morning as a window", function()
  start() clockworks() buy(1) stand(HOMES[1]) local _, D = doorstep() local at = T.need("done", "=doorstep")
  local night = {slept = "8 hours", lines = {"Body: food 40 %, water 30 %", "Money: open bills $42"}}
  local function wake() at.morning = nil w.minute = w.minute + 1440 T.mark() return D.morning(HOMES[1], "Money: open bills $42", nil, night) end
  w.minute = 11 * 1440 + 7 * 60
  T.ok("the window comes, no panel", wake() == true and T.screen() ~= nil and not (T.panel() and T.panel().title == "Good morning"), T.screen())
  local page, words = T.screen(T.screen(), "") T.shot("morning window")
  T.ok("what the night brought", words:find("Slept; 8 hours", 1, true) and words:find("Money; open bills $42", 1, true) and words:find("07:00", 1, true), words)
  T.ok("the time to answer runs", page.time and page.time[2] == 40, page.time and page.time[2])
  local function press(text) for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text then i.on() T.wait(60) return true end end end
  T.ok("coffee does what it did", press("Coffee on the doorstep") and T.sent("fed") == 1 and T.sent("calm") == 1 and T.screen() == nil, T.sent("fed"))
  T.ok("once a day", D.morning(HOMES[1], "", nil, night) == false)
  wake() T.ok("not now: nothing happens", press("Not now") and T.sent("fed") == 0 and T.screen() == nil)
  wake() T.screen_close("danger") T.ok("danger: the window goes and the panel asks", T.screen() == nil and T.panel() ~= nil and T.sent("fed") == 0, T.panel() and T.panel().title) T.answer("coffee") T.wait(60) T.ok("and it answers the same", T.sent("fed") == 1)
  wake() T.need("now", "=window").seconds = 0.5 T.wait(1500) T.ok("nobody answers: it goes by itself", T.screen() == nil and T.sent("fed") == 0)
end)
panelCase("a burglar at the door while you are near", function()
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
  local why T.set("safe", 1000) s.leave = function(q, how, way) if q and not q.over then q.over, why = true, way or "walk" q.gone(how or "done", q) end end
  local function holds() made, why = {ped = here, gone = function() end}, nil T.mark() Q.hold(made) T.wait(60) return select(2, T.sent("suspect_ready")) end
  local v = holds() T.ok("hands up: the police are asked, and the burglar stays", v and v.from == "home" and v.who == tostring(here) and why == nil)
  T.emit("suspect_state", {who = v.who, state = "coming"}) T.wait(60) T.ok("you hear that a car comes", T.told("a patrol car is on its way") and why == nil, T.notices())
  T.emit("suspect_state", {who = v.who, state = "taken"}) T.wait(60) T.ok("taken away", why == "stay" and T.told("the police have the burglar") and T.sent("suspect_drop") == 0, tostring(why))
  v = holds() T.emit("suspect_state", {who = v.who, state = "refused", text = "no road"}) T.wait(60) T.ok("nobody gets through: the burglar runs", why == "flee" and T.told("do not get through"), tostring(why))
  holds() T.till(6000, function() return why ~= nil end) T.ok("nobody answers at all: the same", why == "flee" and T.told("send nobody"), tostring(why))
  s.leave = function(q, reason) if q and not q.over then q.over = true q.gone(reason or "done", q) end end
  T.emit("dog_home", {on = true}) T.wait(60) T.set("safe", 1000) T.mark() made = nil days("", 1) T.wait(300) local barked = T.told("your dog barks") s.leave(made, "time") T.set("dogAt", -1e9)
  T.ok("with the dog at home it barks, and they take half", barked and T.need("safe") == 900 and w.wanted == 0, "$" .. T.need("safe") .. "; " .. T.notices())
end)

panelCase("guests", function()
  start() clockworks() buy(1) stand(HOMES[1]) T.purse(100) T.toggle("People at my homes", false)
  w.minute = 11 * 1440 + 15 * 60 T.mark() T.press("Have guests over ($60)") T.wait(200)
  local _, m = Q.neighbour(HOMES[1].id, 1)
  T.ok("$60, good for the nerves", T.purse() == 40 and T.sent("calm") == 1 and (m == 44 or m == 45), "$" .. T.purse() .. ", neighbours " .. m)
  T.mark() T.press("Have guests over ($60)") T.ok("once a day", T.told("one party a day") and T.purse() == 40, T.notices())
  w.minute = 12 * 1440 + 23 * 60 T.purse(100) T.press("Have guests over ($60)") _, m = Q.neighbour(HOMES[1].id, 1)
  T.ok("late at night the neighbours mind", m >= 28 and m <= 31, "mood " .. m) T.wait(560)      -- the guests would come now: nobody does
end)

panelCase("your friends come to your party", function()
  start() clockworks() buy(1) stand(HOMES[1]) T.set("visit", {k = HOMES[1].id, at = vh.ticks()}, "=people") T.wait(60)      -- nobody looks in
  local S, made = T.need("S", "=people"), {}
  local person, room, free, passer, leave, model = S.person, S.room, S.free, S.passer, S.leave, S.model
  S.passer = function() return 1234 end S.model = function(m) return m ~= "" and m or nil end
  S.person = function(o) local q = {ped = vh.native("PLAYER::PLAYER_PED_ID"), o = o} made[#made + 1] = q return q end S.room = function() return 5 end S.free = function() return true end
  S.leave = function(q, why) if not q.over then q.over = true q.o.gone(why, q) end end
  T.later(function() S.person, S.room, S.free, S.passer, S.leave, S.model = person, room, free, passer, leave, model T.set("guests", {}, "=people") T.set("party", nil, "=people") end)
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", function() end)
  local list = {{name = "Alma", model = "0x10", v = 60}, {name = "Benny", model = "0x11", v = 50, here = true}, {name = "Cleo", model = "0x12", v = 30}, {name = "Dan", model = "0x13", v = 26}}
  local id = vh.on("night_ask", function() vh.emit("night_friends", {list = list}) end) T.later(function() vh.off(id) end)
  local day = 12
  local function party() made, day = {}, day + 1 T.set("guests", {}, "=people") w.minute = day * 1440 + 15 * 60 T.purse(500) T.mark() T.press("Have guests over ($60)") T.till(2200, function() return #made == 2 end) T.wait(60) end
  T.toggle("People at my homes", true) T.toggle("My friends come to my party", true)
  party() T.ok("two friends, not the one who is with you already", #made == 2 and made[1].o.name == "Alma" and made[1].o.model == "0x10" and made[2].o.name == "Cleo" and T.told("Alma: "), (function() local t = {} for i, q in ipairs(made) do t[i] = tostring(q.o.name) .. "/" .. tostring(q.o.text) .. "/" .. tostring(q.o.model) end return table.concat(t, ", ") end)())
  T.mark() made[1].o.on_use(made[1]) T.wait(60) T.ok("you can talk to them", T.panel() ~= nil and T.panel().name == "Alma" and #T.panel().options == 3, T.panel() and T.panel().text) T.shot("party") T.answer("drink") T.wait(60)
  T.press("Have guests over ($60)") T.wait(100) local k, v = T.sent("night_over") T.ok("they remember what you did, once", k == 1 and v.from == "home" and v.good == true and #v.names == 2 and v.what == "we had a drink at your party", v and v.what)
  party() T.mark() for _, q in ipairs(made) do S.leave(q, "far") end T.wait(60) k, v = T.sent("night_over") T.ok("you run away at once: they mind", k == 1 and v.good == false, v and v.what)
  party() T.need("party", "=people").since = vh.ticks() - 61000 T.mark() for _, q in ipairs(made) do S.leave(q, "time") end T.wait(60) k, v = T.sent("night_over") T.ok("they go home by themselves", k == 1 and v.good == true and T.told("Alma: "), v and v.what)
  party() T.mark() for _, q in ipairs(made) do S.leave(q, "the game was loaded") end T.wait(60) T.ok("a load: nothing happened", T.sent("night_over") == 0)
  party() T.mark() w.mission = true T.wait(2300) T.ok("a mission begins: the guests go, and nobody minds", #made == 2 and made[1].over and made[2].over and #T.need("guests", "=people") == 0 and T.sent("night_over") == 0, T.sent("night_over")) w.mission = nil T.wait(2300)
  T.toggle("My friends come to my party", false) party() T.ok("switched off: people from the street", #made == 2 and made[1].o.name == nil and made[1].o.model ~= "0x10" and T.sent("night_ask") == 0, #made) T.toggle("My friends come to my party", true)
  list = {} party() T.ok("nobody has time: people from the street", #made == 2 and made[1].o.on_use == nil and made[1].o.model ~= "0x10", #made) T.mark() for _, q in ipairs(made) do S.leave(q, "time") end T.wait(60) T.ok("and nobody to remember it", T.sent("night_over") == 0)
  T.toggle("People at my homes", false)
end)

panelCase("the court with a full wallet, guests who have gone home, and somebody else after the sleep", function()
  start() clockworks() buy(4) T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 0) stand(FAR)
  local k, t = HOMES[4].id, T.need("tenants", "=people")
  t[k] = {name = "Test Tenant", job = "a nurse", income = 2, noise = 1, rely = 1, ask = 100, owed = 600, days = 0, court = T.need("S", "=people").day() + 1}
  T.purse(20000, 1000) T.fakeVh("cash_add", function() return false, "The wallet is full" end)
  luck(.5, 99) days(k, 1)
  T.till(9000, function() return select(2, T.purse()) > 1000 end)
  T.ok("half of the debt goes into the account", t[k] == nil and select(2, T.purse()) == 1300, "$" .. select(2, T.purse()))

  local S, gone = T.need("S", "=people"), {}
  local person, room, free, passer = S.person, S.room, S.free, S.passer S.passer = function() return 1234 end
  S.person = function(o) local q = {ped = vh.native("PLAYER::PLAYER_PED_ID"), o = o} gone[#gone + 1] = q return q end S.room = function() return 5 end S.free = function() return true end
  T.later(function() S.person, S.room, S.free, S.passer = person, room, free, passer end)
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", function() end)
  T.wait(2500) T.set("guests", {}, "=people") stand(HOMES[4]) T.toggle("People at my homes", true) w.minute = 14 * 1440 + 15 * 60 T.purse(500) T.press("Have guests over ($60)") T.till(5000, function() return #T.get("guests", "=people") == 2 end) T.wait(200)
  T.ok("two guests", #T.get("guests", "=people") == 2, #gone)
  for _, q in ipairs(gone) do if q.o.gone then q.o.gone("time", q) end end
  w.minute = 15 * 1440 + 15 * 60 T.mark() T.press("Have guests over ($60)") T.wait(100)
  T.ok("the next day they come again at the first press", T.told("guests are coming"), T.notices())
  T.toggle("People at my homes", false) T.wait(3000)

  local me, other, loose = vh.native("PLAYER::PLAYER_PED_ID"), nil, nil
  T.fake("PLAYER::PLAYER_PED_ID", function() return other or me end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if on then w.held = e elseif e == w.held then loose = true end end)
  T.toggle("Morning report", false) T.press("Sleep now") T.till(9000, function() return w.held ~= nil end)
  other = vh.spawn_vehicle(vh.find_model("sultan"), FAR, 0) T.later(function() if other then local o = other other = nil vh.delete(o) end end)
  T.till(12000, function() return loose end)
  T.ok("who lay down is let go, not whoever is played now", loose == true, tostring(w.held))
  T.wait(3000) if other then local o = other other = nil vh.delete(o) end
  local S, P, up = T.need("S", "=people"), T.need("people"), nil local still, pose, can = S.still, S.pose, S.canPose
  T.later(function() S.still, S.pose, S.canPose = still, pose, can end)
  S.still = function(p) up = p end S.pose = function() end S.canPose = function() return true end
  local lay = 0 S.pose = function() lay = lay + 1 end
  local function night() T.mark() T.press("Sleep now") T.till(20000, function() return T.told("Slept") or T.told("woke you") end) end
  T.toggle("Lie down before I sleep", false) night() T.ok("the switch is off: nobody lies down", lay == 0, lay .. "")
  T.toggle("Lie down before I sleep", true) night() T.ok("the switch is on: you lie down, and get up again", lay == 1 and up == me, lay .. ", " .. tostring(up))
  T.toggle("Lie down before I sleep", false) up = nil P.lying(true) other = vh.spawn_vehicle(vh.find_model("sultan"), FAR, 0) P.lying(false)
  T.ok("somebody else is played by then: whoever lay down gets up", up == me, tostring(up))
end)

-- Until 2026-12-25 the switch was read from the wrong page and did nothing, so nobody had seen this in the game.
panelCase("lying down, for real", function()
  local S, P = T.need("S", "=people"), T.need("people") local me = S.me()
  if not me or S.car(me) then return T.skip("lying down, for real", "you are not on foot") end
  if T.rehearsal then
    local lain = false                           -- the pretended world has no postures
    T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function() lain = true end) T.fake("PED::IS_PED_USING_SCENARIO_HASH", function() return lain end)
    T.fake("TASK::CLEAR_PED_TASKS_IMMEDIATELY", function() lain = false end) T.fake("TASK::CLEAR_PED_TASKS", function() lain = false end)
    T.fake("PED::GET_PED_BONE_COORDS", function(p) local a = S.pos(p) return {x = a.x, y = a.y, z = a.z + (lain and -0.5 or 0.65)} end)
  end
  T.later(function() P.lying(false) end)
  if not T.rehearsal and T.panel() then T.answer(nil) T.wait(300) end      -- a question still open holds you where you stand
  local function high() local h = P.head(me) return h and string.format("%.2f m", h) or "not said" end
  local stood, from = high(), vh.ticks()
  P.lying(true) local runs = T.till(6000, function() return S.runs(me, "sleep") or S.runs(me, "lie") end) and vh.ticks() - from
  local way = {} T.till(15000, function()
    if #way < (vh.ticks() - from) // 1000 then way[#way + 1] = high() end
    local h = P.head(me) return h and h < 0.2 end)
  local lay, h = vh.ticks() - from, P.head(me) T.wait(700)
  T.value("the head above the middle", string.format("standing %s, after each second %s", stood, table.concat(way, ", ")))
  T.game("you lie before the screen goes dark", h ~= nil and h < 0.2 and lay < 12000, string.format("the posture runs after %s ms, you lie after %d ms", tostring(runs), lay)) T.shot("lying down")
  from = vh.ticks() P.lying(false, true) local up = T.till(3000, function() local a = P.head(me) return a and a > 0.45 end)
  T.game("and are up again while it is dark", up, string.format("%d ms, %s", vh.ticks() - from, high())) T.wait(300) T.shot("up again")
  T.wait(1500) from = vh.ticks()                 -- the same without the way down, only to know
  vh.native("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", me, vh.joaat(S.poses.sleep[1]), 0, false, 0, -1.0, false)
  local at = T.till(12000, function() local a = P.head(me) return a and a < 0.2 end)
  T.value("without the way down you lie after", at and vh.ticks() - from .. " ms" or "not within 12 s")
  vh.native("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me, false, true)
end)

panelCase("furniture you can see", function()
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

panelCase("what the others hear of your home", function()
  start() clockworks() buy(1) T.purse(5000) stand(HOMES[1])
  T.press("Kitchen ($1200)") T.press("Training corner ($900)") T.mark() T.till(9000, function() return T.sent("at_home") > 0 end) T.wait(2300)      -- its next look, two seconds later, says nothing
  local k, a = T.sent("at_home")
  T.ok("every four seconds: kitchen and training corner", k == 1 and a.kitchen == true and a.gym == true and a.dog == false and a.id == "starlet", tostring(k))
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

panelCase("money with a load in the middle", function()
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

panelCase("what is wrong with a home, and a survey", function()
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

panelCase("hidden faults come to light once it is yours, and grow", function()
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

panelCase("a viewing with the agent", function()
  begin(FAULTS) T.wait(1700) at(10, 12)      -- 1.5 s after a load the dates are said once more, and who was met waits again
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
  stand(FAR) L.book(h, 3) at(11, 13) do local S = T.need("S", "=people") local was = S.engaged S.engaged = function() return "custody" end T.mark() L.tick() S.engaged = was end
  T.ok("in a cell at that hour: a day later, and no harm", L.trust(i) == 55 and L.visit() ~= nil and L.visit().day == T.need("S", "=people").day() + 1 and T.sent("mail") == 0, L.trust(i) .. ", " .. tostring(L.visit() and L.visit().day)) L.visit().day = L.visit().day - 1
  T.mark() L.tick()
  T.ok("not there: they remember it", L.trust(i) == 40 and L.visit() == nil and T.sent("mail") == 1 and T.told("missed the viewing"), tostring(L.trust(i)))
  L.book(h, 3) L.cancel() T.ok("called off in time: no harm", L.trust(i) == 40 and L.visit() == nil, tostring(L.trust(i)))
  for a = 1, 4 do local c = 0 for _, x in ipairs(LIST) do if L.agent(x) == a then c = c + 1 end end T.value(L.AGENTS[a][1] .. ": homes", c) end
end)

panelCase("the agent stands at the door", function()
  begin(FAULTS) clockworks() at(10, 13)
  local s, here = T.need("S", "=people"), vh.native("PLAYER::PLAYER_PED_ID")
  local person, leave, room, made = s.person, s.leave, s.room, nil
  s.person = function(o) made = {ped = here, gone = o.gone, o = o} return made end s.room = function() return 2 end
  s.leave = function(q, why) if q and not q.over then q.over = true if q.gone then q.gone(why or "done", q) end end end
  T.set("look", function() return 1 end, "=people") T.later(function() s.person, s.leave, s.room = person, leave, room end)
  local h = pick("capri") A.looks.book(h, 1) at(10, 14) stand(h, 5) A.looks.tick() T.wait(200)
  T.ok("somebody with a name, at the home for sale", made ~= nil and made.o.name == A.looks.AGENTS[A.looks.agent(h)][1] and math.abs(made.o.at.x - h.x) < 3, made and made.o.name or "nobody")
  do local L, i = A.looks, A.looks.agent(h) local was = L.trust(i) local first = made made.gone("time", made) T.ok("nobody said a word: no trust for it", L.trust(i) == was and L.visit() == nil, was .. " to " .. L.trust(i))
    local S = T.need("S", "=people") local by = S.byYou S.byYou = function() return true end L.book(h, 1) at(10, 16) L.tick() T.wait(200) if made ~= first then made.gone("dead", made) end S.byYou = by
    T.ok("dead by your hand: they do not trust you more for it", L.trust(i) < was, was .. " to " .. L.trust(i)) L.book(h, 1) at(10, 18) L.tick() T.wait(200) end
  made.o.on_use(made) T.wait(100) T.ok("you talk to them", T.panel() and #T.panel().options == 8, "")
  T.answer("offer") T.wait(100) T.ok("an offer at once", T.panel() and T.panel().text:find("You say", 1, true) ~= nil and made.over == true and Q.door == nil, T.panel() and T.panel().text or "none")
end)

panelCase("haggling", function()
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

windowCase("buying at the door, an offer and your own door, as windows", function()
  begin() at(10, 12) local h, R = pick("bigday"), A.talks T.purse(3000, 5000) while T.panel() do T.answer(nil) end      -- what other cases left open
  local function asked() local p = T.panel() return p and p.options and #p.options > 0 end      -- a key on offer is no question
  local function words() return (select(2, T.screen(T.screen() or "none", ""))) or "" end
  local function press(text) for _, i in ipairs((T.screen(T.screen() or "none", "")) or {}) do if i.text == text and i.on and not i.why then i.on() T.wait(60) return true end end end
  T.need("offerPanel", "=estate")(h) local s = words() T.shot("home for sale")
  T.ok("the price, what it is, and what the bank says", s:find("Price; $2,200", 1, true) and s:find("Part of town; ", 1, true) and s:find("No mortgage under $10,000", 1, true) and s:find("Account $5,000", 1, true) and not asked(), s .. " " .. tostring(T.panel() and T.panel().kind) .. tostring(T.panel() and T.panel().name .. T.panel().text))
  T.ok("no mortgage on so little", not press("Mortgage over 10 days"))
  T.need("seller", "=talks").bigday = {why = 4, floor = .92, since = T.need("S", "=people").day()}
  T.ok("to the offer", press("Make an offer")) s = words() T.shot("home offer") T.ok("your reason, and how often today", s:find("You say; ", 1, true) and s:find("3 of 3", 1, true), s)
  T.ok("15 % less: no", press("15 % less") and R.left(h) == 2 and T.screen() == nil and R.agreed(h) == nil, R.left(h))
  T.need("offerPanel", "=estate")(h) T.screen_close("closed") T.ok("Esc buys nothing", owned().bigday == nil and T.purse() == 3000 and not asked(), T.purse())
  T.need("offerPanel", "=estate")(h) T.ok("bought from the wallet", press("Pay in full") and owned().bigday == true and T.purse() == 800, T.purse())
  T.need("homePanel", "=estate")(h) s = words() T.shot("own home") T.ok("your door: what it is worth", s:find("Worth today; ", 1, true) and s:find("Sleep", 1, true), s) T.screen_close("closed") T.ok("and gone", T.screen() == nil and not asked())
end)
panelCase("a deposit", function()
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

panelCase("the register, a surety, and a seller who backs out", function()
  begin(OTHERS) at(10, 12) T.purse(20000, 300000) luck(.5, 99)
  local h, R, W = pick("capri"), A.talks, A.trust
  T.later(function() T.set("worstAt", -1e9, "=trust") T.set("surety", nil, "=trust") end)
  T.set("surety", nil, "=trust") T.set("worstAt", -1e9, "=trust")
  T.ok("nobody knows anything: 2 % and 10 %", R.deposit(h) == 3160 and W.least() == 10 and W.text() == nil, "$" .. R.deposit(h))
  T.emit("register", {worst = 3}) T.wait(60) T.ok("a severe matter: 6 %, and 30 % down", R.deposit(h) == 9480 and W.least() == 30 and A.loans.why(h, 20):find("at least 30 %", 1, true) ~= nil, "$" .. R.deposit(h))
  T.mark() W.ask() T.wait(60) local _, v = T.sent("vouch_ask") T.emit("vouch", {id = v.id, list = {{name = "Al", from = "friends", trust = 55}, {name = "Ana", from = "neighbours", trust = 70}}}) T.wait(950)
  T.ok("somebody vouches: one step down", R.deposit(h) == 6320 and W.least() == 20 and T.told("Ana vouches for you"), "$" .. R.deposit(h))
  T.emit("register", {worst = 0}) T.wait(60) T.ok("a clean register needs nobody", R.deposit(h) == 3160 and W.whyNoAsk() ~= nil)
  local parts = {} T.fakeVh("better", {running = function(id) return parts[id] == true end, level = function() end})
  parts["court-office"] = true R.agree(h, 140000) R.of(h).held = 2800 T.mark() W.backsOut(h, R.of(h)) T.wait(60)
  local _, c = T.sent("claim_open") T.ok("kept back: a small claim", c ~= nil and c.sum == 2800 and c.kind == "deposit" and c.against == "The seller" and R.held(h) == 0, vh.json.encode(c))
  parts["court-office"] = nil R.agree(h, 140000) R.of(h).held = 2800 local wallet, bank = T.purse() W.backsOut(h, R.of(h)) T.till(9000, function() local a, b = T.purse() return a + b == wallet + bank + 2800 end)
  local a, b = T.purse() T.ok("nobody looks after claims: the agency gets it back", a + b == wallet + bank + 2800, "$" .. a + b)
end)

panelCase("what Neighbours hears, and a limit on rents", function()
  begin() at(10, 12) own("capri") T.mark() T.emit("home_folk_ask", {}) T.wait(60) local _, v = T.sent("home_folk")
  T.ok("the street of each home", v ~= nil and #v.list == 1 and v.list[1].k == "capri" and #v.list[1].people == 2 and v.list[1].safe == 40 and v.list[1].x ~= nil and v.list[1].people[1].name == Q.neighbour("capri", 1), vh.json.encode(v))
  local _, before = Q.neighbour("capri", 1) T.emit("home_mood", {k = "capri", i = 1, by = 9}) T.wait(60) T.ok("their mood follows", select(2, Q.neighbour("capri", 1)) == math.min(100, before + 9))
  T.emit("home_watch", {k = "capri", till = T.need("S", "=people").day() + 3}) T.wait(60) T.ok("somebody watches the house", Q.risk(pick("capri")) == 0)
  T.mark() T.emit("town_rule_ask", {}) T.wait(60) T.ok("it obeys the limit on rents", T.sent("town_rule_obey") == 1) T.slide("Rent each day", 2)
  stand(FAR) local function rent() local was = T.need("rentTotal") noon() return T.need("rentTotal") - was end
  local full = rent() T.emit("town_rule", {id = "rents", till = T.need("S", "=people").day() + 5}) T.wait(60) local less = rent()
  T.ok("a fifth less while it holds", full > 0 and math.abs(less - full * 0.8) <= 1, full .. ", " .. less) T.emit("town_rule", {}) T.wait(60)
  for _, x in ipairs({5, {}, {k = 5, i = 1, by = 1}, {k = "nowhere", till = 9}}) do T.emit("home_mood", x) T.emit("home_watch", x) T.emit("register", x) T.emit("vouch", x) end T.wait(60)
end)

panelCase("somebody else wants it", function()
  begin(OTHERS) at(10, 12) luck(.5, 99)
  local h, R = pick("capri"), A.talks
  T.mark() R.wants(h, 1) local r = R.rival(h)
  T.ok("a name, a first bid, a letter", r ~= nil and r.bid == 150000 and r.limit == 158000 and T.sent("mail") == 1, r and tostring(r.bid))
  T.ok("below their limit they go on", R.bid(h, 153000) == false and R.rival(h).bid == 156000, tostring(R.rival(h).bid))
  T.ok("above it the home is promised to you", R.bid(h, 159000) == true and R.rival(h) == nil and A.price(h) == 159000, tostring(A.price(h)))
  R.of(h).deal = nil R.wants(h, 1) noon()
  T.ok("no answer: sold at noon", R.gone(h) and T.told("sold to") and #A.forSale() == homes() - 1, tostring(#A.forSale()))
  T.purse(0, 300000) A.E.buy(h) T.ok("nobody buys a sold home", not owned().capri, T.notices())
  T.ok("its page says so", (T.phone("estate", "h:capri"))[1].text:find("Somebody else has it", 1, true) == 1, "")
  for _ = 1, 4 do noon() end T.ok("four days later it is back", not R.gone(h) and #A.forSale() == homes(), tostring(#A.forSale()))
  h = pick("capri") R.agree(h, 140000) R.of(h).held = 2800 A.fav.capri = true luck(.5, 1) noon() T.ok("a reserved home is left alone", R.rival(h) == nil, "") A.fav.capri = nil
end)

panelCase("a forced sale", function()
  begin(OTHERS, FAULTS) at(10, 12) luck(.5, 99) T.purse(0, 200000)
  local h, M = pick("capri"), A.hammer
  T.mark() M.set(h, {.6, .55}, .05)
  T.ok("told the day before, from half the price", M.lot().bid == 79000 and T.sent("mail") == 1 and T.sent("date_add") == 1 and M.why() == "Not before 14:00 on the day", tostring(M.lot().bid))
  at(11, 14) T.set("rentDay", 11) T.ok("open from 14:00", M.open() and M.why() == nil, tostring(M.why()))
  T.mark() M.bid() T.ok("your bid", M.lot().by == "you" and M.lot().bid == 79000 and M.why() == "The highest bid is yours", "")
  T.set("nextAt", 0, "=hammer") M.tick(vh.ticks()) local first, more = M.lot().by, M.lot().step
  T.ok("one of them goes on", first ~= "you" and M.lot().bid == 79000 + M.lot().step, tostring(first))
  local bids = 0 while M.lot().state ~= "over" and bids < 60 do if M.lot().by ~= "you" then M.bid() end T.set("nextAt", 0, "=hammer") M.tick(vh.ticks()) bids = bids + 1 end
  settled() local paid = 200000 - select(2, T.purse())
  T.ok("three calls, and it is yours a step above the best limit", owned().capri == true and paid > 94800 and paid <= 94800 + 2 * more and T.told("going twice"), "$" .. paid)
  T.ok("the fees nobody paid come with it", A.keep.account("capri") == 7900, tostring(A.keep.account("capri")))
  T.set("lot", nil, "=hammer") M.set(pick("keyhouse"), {.55}, 0) at(12, 14) M.bid() T.need("lot", "=hammer").who = "somebody else" T.set("nextAt", 0, "=hammer") T.mark() local bank = select(2, T.purse()) M.tick(vh.ticks()) settled()
  T.ok("another one is played before the hammer falls: their bid is off, and nobody pays for it", M.lot().by ~= "you" and not owned().keyhouse and select(2, T.purse()) == bank and T.told("your bid is off"), T.notices()) at(11, 15)
  h = pick("keyhouse") T.set("lot", nil, "=hammer") M.set(h, {.9}, 0) at(12, 18) M.tick(vh.ticks())
  T.ok("without you somebody else has it", A.talks.gone(h) and M.lot().state == "over", "")
  T.set("lot", nil, "=hammer") luck(.5, 1) M.noon() T.ok("now and then there is one", M.lot() ~= nil and M.home().kind ~= "room" and M.home().price < 200000, M.home() and M.home().id)
end)

panelCase("part exchange", function()
  begin() at(10, 12) local h, o, R = pick("fairway"), own("capri"), A.talks
  A.loan.capri = {left = 45360, days = 9, rate = .006, amount = 100000, open = 0, missed = 0}
  T.ok("92 % of its worth less the mortgage", R.credit(o) == 100000, tostring(R.credit(o)))
  T.purse(0, 519999) T.ok("not with a dollar short", R.whyNoSwap(h, o) == "Not enough money", tostring(R.whyNoSwap(h, o)))
  T.purse(0, 600000) R.swap(h, o) settled()
  T.ok("one booking: the new home for the old one", owned().fairway == true and not owned().capri and A.loan.capri == nil and select(2, T.purse()) == 80000, "$" .. select(2, T.purse()))
  T.ok("both are written down", A.sales.sold()[1].name == "Gulf Breeze House" and T.need("paid").fairway == 620000, "")
  T.ok("not for a cheaper one", R.whyNoSwap(pick("capri"), h) == "It has to be a dearer home", tostring(R.whyNoSwap(pick("capri"), h)))
end)

panelCase("prices by part of town", function()
  begin() T.toggle("Prices move", true) at(10, 12) local n = T.need("town", "=town")
  T.ok("eighteen parts", #A.town.areas == 18, tostring(#A.town.areas))
  local market = T.need("market", "=estate") T.keep(market) for k in pairs(market) do market[k] = nil end
  math.randomseed(7) local name = pick("capri").area
  T.emit("headlines", {list = {{text = "Shots at the harbour", kind = "crime", area = name, day = 1}, {text = "Another robbery", kind = "crime", area = name, day = 1}}}) T.wait(60)
  T.emit("headlines", {list = {{text = "Shots at the harbour", kind = "crime", area = name, day = 1}}}) T.wait(60)
  T.ok("each headline counts once", math.abs(T.need("push", "=town")[name].by + .04) < 1e-9, tostring(T.need("push", "=town")[name].by))
  A.town.noon() T.ok("two robberies: prices fall there", n[name].i < .975 and n[name].i > .94 and n[name].why == "Another robbery", tostring(n[name].i))
  do local push = T.need("push", "=town") T.emit("headlines", {list = {{text = "Another robbery", kind = "crime", area = name, day = 1}}}) T.wait(60) T.ok("the paper of yesterday still lies there: not a second time", push[name] == nil, push[name] and tostring(push[name].by)) end
  T.emit("area_name", {area = name, value = 100, known = true}) T.wait(60)
  for _ = 1, 80 do A.town.noon() end T.ok("a good name lifts them", n[name].i > 1.03 and n[name].i <= 1.25 and #n[name].hist == 30, tostring(n[name].i))
  T.ok("the price follows", A.price(pick("capri")) > 158000 and T.phone("estate", "area:" .. name)[1].kind == "chart", A.money(A.price(pick("capri"))))
  for _ = 1, 100 do T.need("push", "=town")[name] = {by = -1, why = "x"} A.town.noon() end T.ok("never below 80 %", n[name].i >= .8, tostring(n[name].i))
  T.toggle("Prices move", false) T.ok("switched off: as listed", A.price(pick("capri")) == 158000, tostring(A.price(pick("capri"))))
end)

panelCase("a mortgage worked out by yourself", function()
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

panelCase("when an instalment is missing", function()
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
  local name = pick("keyhouse").name:gsub(" %(.*%)$", "")
  for _, b in ipairs({{{from = "Clinic", what = "a cast"}, false}, {{from = "Leonida Homes", what = "mortgage: another home"}, false}, {{from = "Leonida Homes", what = "mortgage: " .. name:sub(1, 40)}, true}}) do
    A.loan.keyhouse.late, A.loan.keyhouse.left, A.loan.keyhouse.days = 5, 9000, 10 T.set("econ", {late = true, score = 640, lates = {b[1]}}, "=estate") T.set("econAt", vh.ticks(), "=estate") noon()
    T.ok("late: " .. b[1].what .. (b[2] and ": counts" or ": the mortgage is paid, nothing counts"), A.loan.keyhouse.late == (b[2] and 6 or nil), tostring(A.loan.keyhouse.late))
  end
  A.loan.keyhouse.late = 7 T.set("econ", {late = true, score = 640}, "=estate")
  T.set("econAt", vh.ticks(), "=estate") noon() T.ok("eight days in a row: gone", not owned().keyhouse, "")
  T.set("econAt", -99999, "=estate")
end)

panelCase("upkeep, builders and what they build", function()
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

panelCase("the insurance, cameras and burglars", function()
  begin(FAULTS) at(10, 12) local K, h = A.keep, own("capri") T.need("extras").capri = {safe = true} T.slide("Burglars, chance a day", 20) stand(FAR) T.purse(0)
  local function night2() T.set("safe", 1000) w.minute = w.minute + 1440 T.need("rentStep")() return T.need("safe") end
  luck(.5, 20) T.ok("20 % are gone", night2() == 800, tostring(T.need("safe")))
  K.insure("capri") T.mark() T.ok("insured: half of it comes back", night2() == 800 and T.need("owed", "=estate")[1].sum == 100, "")
  T.set("nextOwe", 0, "=estate") tick() T.ok("into your wallet", T.purse() >= 100 and #T.need("owed", "=estate") == 0, "$" .. T.purse())
  K.of("capri").ext = {cameras = true} T.ok("cameras: they take half", night2() == 900, tostring(T.need("safe")))
  local _, i = K.costs(h) T.ok("and the insurance costs half", i == 40, tostring(i))
end)

panelCase("guests by the night", function()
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

panelCase("letters, your address, a housewarming, an older note about a car", function()
  begin(FAULTS) at(10, 16) luck(.5, 99) local K, h = A.keep, pick("canal")
  T.purse(20000, 200000) use("h:canal", "Pay in full") settled() T.need("doors").canal = {x = h.x, y = h.y, z = h.z}
  T.ok("a first letter is in the letterbox", K.letters("canal") == 1 and item("post:canal", "Welcome to the street") ~= nil, tostring(K.letters("canal")))
  K.post("canal", "Building market", "10 % off", "coupon") local full = K.upCost(h, 1) K.read("canal") T.ok("a coupon counts once it is read", K.letters("canal") == 0 and K.upCost(h, 1) < full * .93, K.upCost(h, 1) .. " of " .. full)
  K.setAddress("canal") T.mark() T.emit("docs_ask", {}) T.wait(100) local _, d = T.sent("docs") local said for _, f in ipairs(d.list[1].items[1].fields) do if f[1] == "Your address" then said = f[2] end end
  T.ok("the deed names your address", said == "yes" and #d.list == 1, tostring(said))
  stand(h, 3) T.purse(500) Q.mood("canal", 0) local _, before = Q.neighbour("canal", 1) K.warming(h) local _, after = Q.neighbour("canal", 1)
  T.ok("a housewarming: the neighbours like you", T.purse() == 380 and after == before + 25, before .. " to " .. after) T.ok("once", K.whyNoWarming(h) ~= nil, "")
  K.of("canal").car = {x = 1, y = 2, z = 3, day = 4} T.ok("the page has no place for a car any more", item("up:canal", "Note where my car stands") == nil and item("up:canal", "Lead me to my car") == nil and item("up:canal", "My address") ~= nil and K.of("canal").car.x == 1, "")
  local parts = {} T.fakeVh("better", {running = function(id) return parts[id] == true end}) T.ok("without Market nothing is said about cars", item("up:canal", "Leave your car before the house") == nil, "") parts.market = true T.ok("with it: where to leave it", item("up:canal", "Leave your car before the house") ~= nil, "")
end)

panelCase("selling by yourself", function()
  begin(FAULTS) at(10, 12) local X, h = A.sales, own("capri") T.purse(0, 1000)
  X.start("capri", 2) luck(.5, 99) noon() T.ok("nobody every day", A.sale.capri.visit == nil, "") luck(.5, 1) T.mark() noon()
  T.ok("a buyer wants to see it", A.sale.capri.visit ~= nil and T.sent("mail") == 1 and T.sent("date_add") == 1 and not A.sale.capri.offer, "")
  do local S, s, own_ = T.need("S", "=people"), A.sale.capri, nil local was, day = S.engaged, s.visit.day S.engaged = function() return "hospital" end s.visit.day = S.day() - 1 X.day("capri", s, h) S.engaged = was
    T.ok("in hospital when they came: they come again", s.visit ~= nil and s.visit.day == S.day() + 1 and s.offer == nil, "") s.visit.day = day end
  luck(.5, 50) w.minute = w.minute // 1440 * 1440 + 1440 + A.sale.capri.visit.hour * 60 stand(h, 4) X.tick() T.wait(100) T.ok("they are at the door", T.panel() and T.panel().text:find("the owner", 1, true) ~= nil, T.panel() and T.panel().text)
  T.answer("plain") T.wait(120) local s = A.sale.capri T.ok("an offer without the agent's 3 %", s.offer ~= nil and s.offer >= 150000 and A.net("capri", s.offer) == s.offer and s.visit == nil, tostring(s.offer))
  s.offer, s.limit = 150000, 153500 T.ok("once you may ask for more", X.more("capri", 2) == "yes" and s.offer == 153000 and X.more("capri", 2) == nil, tostring(s.offer))
  s.tried = nil T.ok("the last word", X.more("capri", 2) == "last" and s.offer == 153000, "") s.tried, s.limit = nil, 140000 T.ok("too much: gone", X.more("capri", 4) == "gone" and s.offer == nil, "")
  s.offer, s.days, s.cond = 150000, 3, "bank" A.keep.of("capri").acct = 0 settled() T.mark() use("my:capri", "Accept") T.ok("their bank first", owned().capri == true and s.wait ~= nil and T.need("deal", "=estate") == false, "") stand(FAR)
  w.minute = w.minute // 1440 * 1440 + 720 noon() noon() T.ok("two days later it said yes", s.wait == nil and s.cond == nil and s.offer == 150000, "")
  A.keep.of("capri").acct = 0 settled() local had = select(2, T.purse()) T.mark() use("my:capri", "Accept") settled()      -- the running costs of these days are not booked in between
  local n, i = T.sent("income") T.ok("sold: all of it is yours", not owned().capri and select(2, T.purse()) == had + 150000, "$" .. select(2, T.purse()) .. " from $" .. had)
  T.ok("Economy hears of the sale, once, with what it had cost", n == 1 and i.kind == "sale" and i.sum == 150000 and i.cost == 150000, tostring(n)) T.ok("the list has it", X.sold()[1].offer == 150000 and X.sold()[1].paid == 158000 and item("sold", "Profit in all").right == "-$8,000", item("sold", "Profit in all").right)
  own("keyhouse") T.need("faults", "=looks").keyhouse = {f = {roof = 2}, known = {roof = T.need("S", "=people").day()}} X.start("keyhouse", 2) A.sale.keyhouse.visit = {day = 0, hour = 12, name = "Test Buyer"}
  luck(.5, 50) T.mark() local word = X.show("keyhouse", "quiet") T.ok("said nothing: they find it, and go without an offer", A.sale.keyhouse ~= nil and A.sale.keyhouse.visit == nil and A.sale.keyhouse.offer == nil and tostring(word):find("seen the walls", 1, true) ~= nil and T.told("found what you did not say"), tostring(word) .. "; " .. T.notices())
  X.offer("keyhouse", .97, "repair") T.mark() use("my:keyhouse", "Accept") T.ok("not sold before that", owned().keyhouse == true and T.told("first the repairs"), T.notices())
end)

panelCase("a forced sale won while another payment is on its way", function()
  for _, late_ in ipairs({false, true}) do
    begin(OTHERS) luck(.5, 99) local a = account(300000) at(20, 15)
    A.hammer.set(pick("capri"), {.4, .4}, .02) local lot = T.need("lot", "=hammer") lot.day = T.need("S", "=hammer").day() lot.bid, lot.by, lot.calls = 79000, "you", 2 T.set("nextAt", 0, "=hammer")
    own("sundown") A.loan.sundown = {left = 90000, days = 9, rate = .006, amount = 100000, open = 0, missed = 0} T.ok("another payment is on its way", A.loans.extra("sundown", 20000) ~= false and A.busy() ~= nil, T.notices())
    if late_ then at(20, 19) end T.mark() A.hammer.tick(vh.ticks()) T.ok("the hammer waits for the bank", lot.state ~= "over" and not T.told("not bought"), T.notices())
    a.book() T.wait(1700) tick() T.ok("the other one is booked", A.loan.sundown.left <= 70000, tostring(A.loan.sundown.left)) for _ = 1, 4 do T.set("nextAt", 0, "=hammer") A.hammer.tick(vh.ticks()) if lot.state == "over" or not a.out then break end a.book() T.wait(1700) tick() end T.ok("then it falls", a.out == 79000 and lot.state == "over", tostring(a.out)) a.book() T.wait(1700) tick() T.ok("and the home is yours", owned().capri == true, T.notices())
  end
end)

panelCase("money for you, with a wallet that is almost full", function()
  begin(OTHERS) local a = account(100000) local cash = 18000 T.fakeVh("cash", function() return cash end)
  T.fakeVh("cash_add", function(sum) local fits = math.min(sum, 20000 - cash) if fits <= 0 then return false, "the wallet is full" end cash = cash + fits return true, "" end)      -- the rest goes into the account by itself, and nobody hears of it
  A.owe(2240, "Paid in cash: a dock", "dirty") T.wait(3500) tick() T.ok("not in two halves: into the account, and still owed until it is there", cash == 18000 and #T.need("owed", "=estate") == 1 and A.busy() ~= nil, cash .. ", " .. #T.need("owed", "=estate"))
  a.into = nil T.emit("player_spawned", {}) T.till(12000, function() return a.into == 2240 end) T.ok("a save from just before it: asked for again at once", a.into == 2240 and a.orders == 2, tostring(a.into) .. ", " .. a.orders)
  a.book() T.wait(1700) tick() T.ok("there, once", a.last == 2240 and #T.need("owed", "=estate") == 0, tostring(a.last) .. ", " .. #T.need("owed", "=estate"))
end)
panelCase("the other one is played before the account shows it", function()
  begin(OTHERS) at(20, 12) local a, who = account(400000), "player_jason" T.fakeVh("model_name", function() return who, "ped" end)
  T.need("estate").buy(pick("capri")) T.ok("on its way", A.busy() ~= nil, T.notices()) T.fakeVh("bank", function() return 777 end) who = "player_lucia" T.emit("player_spawned", {}) T.wait(300) tick() T.ok("it waits for the one who paid", T.need("parked", "=estate").jason ~= nil and not owned().capri)
  T.ok("and holds up nobody else", A.busy() == nil and not T.need("deal", "=estate"), tostring(A.busy()))
  own("starlet") A.keep.of("starlet").acct = 120 T.purse(500) T.ok("Lucia pays for another home", A.keep.pay("starlet") == nil and T.purse() == 380 and A.keep.account("starlet") == 0, "$" .. T.purse())
  T.ok("but not for the one that is being booked", A.pay(100, {kind = "acct", k = "capri", text = "x"}) ~= nil and T.purse() == 380 and T.need("E", "=estate").booked("capri"), "$" .. T.purse())
  A.loan.capri = {left = 9000, days = 9, rate = .006, amount = 10000, open = 1060, missed = 0, due = true} tick() T.ok("nor is an instalment for it a missed one", A.loan.capri.missed == 0 and A.loan.capri.due == true, tostring(A.loan.capri.missed)) A.loan.capri = nil T.purse(0)
  a.book() T.fakeVh("bank", function() return a.b end) who = "player_jason" T.wait(1700) tick() T.ok("back again: the home is yours", owned().capri ~= nil, T.notices())
end)

panelCase("money for one of you, and the other one is played", function()
  begin(OTHERS) at(20, 12) local a, who = account(1000), "player_jason" T.fakeVh("model_name", function() return who, "ped" end) local add = vh.cash_add
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) A.owe(3000, "Test money") T.wait(100) T.set("nextOwe", 0, "=estate") tick() T.ok("on its way to Jason", a.into == 3000 and #T.need("owed", "=estate") == 1, tostring(a.into))
  who = "player_lucia" T.fakeVh("cash_add", add) T.purse(0) T.set("nextOwe", 0, "=estate") tick() T.set("nextOwe", 0, "=estate") tick() T.ok("Lucia does not get it as well", T.purse() == 0 and #T.need("owed", "=estate") == 0, "$" .. T.purse())
  who = "player_jason" a.book() T.wait(1700) tick() T.ok("Jason has it, once", a.b == 4000 and #T.need("owed", "=estate") == 0 and T.need("deal", "=estate") == false and T.purse() == 0, a.b .. ", " .. #T.need("owed", "=estate"))
end)
panelCase("a sale is being booked: not sold a second time at the door", function()
  begin() at(20, 12) account(400000) own("starlet") stand(HOMES[1]) T.purse(0) T.set("deal", {kind = "sell", k = "starlet", sum = 2000, from = 400000, into = true, text = "x"}, "=estate") T.set("till", vh.ticks() + 60000, "=estate")
  T.mark() T.press("Sell this home") T.ok("the bank first", owned().starlet == true and T.purse() == 0 and T.told("the bank is busy"), T.notices())
  T.set("deal", false, "=estate") T.press("Sell this home") T.ok("then it is sold", not owned().starlet and T.purse() > 0, "$" .. T.purse())
end)
panelCase("the bank takes the home with your only safe", function()
  begin() at(20, 12) local h = own("capri") T.need("extras").capri = {safe = true} T.set("safe", 700) T.purse(0) T.mark() T.need("H", "=estate").taken(h) T.wait(100) T.set("nextOwe", 0, "=estate") tick()
  T.ok("what was in it is paid out", T.need("safe") == 0 and T.purse() == 700 and T.told("What was in the safe"), "$" .. T.purse() .. ", " .. T.notices())
  h = own("capri") own("starlet") T.need("extras").capri, T.need("extras").starlet = {safe = true}, {safe = true} T.set("safe", 700) T.purse(0) T.need("H", "=estate").taken(h) T.wait(100) T.set("nextOwe", 0, "=estate") tick()
  T.ok("with another safe it stays where it is", T.need("safe") == 700 and T.purse() == 0, "$" .. T.need("safe"))
end)
panelCase("a deposit and a forced sale of the same home", function()
  begin(OTHERS) at(10, 12) T.purse(5000, 300000) local h, R, M = pick("capri"), A.talks, A.hammer
  M.set(h, {.6}, 0) T.ok("nobody can reserve it", (R.whyNot(h) or ""):find("The court sells it", 1, true) ~= nil, tostring(R.whyNot(h))) R.hold(h) T.ok("and nothing is taken", T.purse() == 5000 and R.held(h) == 0, "$" .. T.purse())
  T.set("lot", nil, "=hammer") R.agree(h, 140000) R.hold(h) T.ok("reserved before", R.held(h) == 2800 and T.purse() == 2200, "$" .. T.purse())
  M.set(h, {.9}, 0) at(12, 18) T.mark() M.tick(vh.ticks()) T.wait(100) T.set("nextOwe", 0, "=estate") tick() T.ok("sold to somebody else: your deposit comes back", T.purse() == 5000 and R.held(h) == 0 and T.told("Deposit back"), "$" .. T.purse())
end)
panelCase("coffee for the builders of a renovation", function()
  begin() at(10, 12) stand(FAR) own("crosstown") local works, D = T.need("works", "=estate"), T.need("E", "=estate") works.crosstown = {done = 1, hired = true}
  local b = D.building(pick("crosstown")) T.ok("a firm is at work", b ~= nil and b.hired == true) b.coffee = true D.keepWorks()
  T.ok("remembered on the next visit, and saved", D.building(pick("crosstown")).coffee == true and vh.store.get("home.works", {}).crosstown.coffee == true) noon() T.ok("the next job is a new one", works.crosstown.done == 2 and not works.crosstown.coffee, tostring(works.crosstown.done))
end)
panelCase("once a day is not once a month", function()
  begin() at(10, 12) own("starlet") stand(HOMES[1]) T.need("extras").starlet = {cabinet = true} T.fakeVh("give_item", function() return true end) local month = 0 T.fake("CLOCK::GET_CLOCK_MONTH", function() return month end)
  T.press("Open the medicine cabinet") T.mark() T.press("Open the medicine cabinet") T.ok("once a day", T.told("that was all for today"), T.notices())
  month = 1 T.mark() T.press("Open the medicine cabinet") T.ok("the same date a month later is another day", not T.told("that was all for today"), T.notices())
end)
panelCase("a tenant's debt, and a day you have slept away", function()
  start() clockworks() buy(4) T.slide("Burglars, chance a day", 0) T.slide("Rent each day", 2) stand(FAR) T.purse(0)
  local k, t, base = HOMES[4].id, T.need("tenants", "=people"), Q.base(HOMES[4]) local real = math.random T.later(function() math.random = real T.set("rentLived", 1) end)
  local function day(lived, roll) math.random = function(a, b) if not a then return .5 elseif a == 100 and not b then return roll end return b and a or 1 end w.minute = w.minute + 1440 T.set("rentLived", lived) T.need("rentStep")() math.random = real if t[k] then t[k].broken = nil end end
  t[k] = {name = "Test Tenant", job = "a nurse", income = 2, noise = 1, rely = 3, ask = 100, owed = 0, days = 0}
  day(.1, 100) T.ok("nothing came: the debt of a tenth of a day", t[k].owed == math.floor(base * .1 + .001), t[k].owed .. " of " .. base)
  t[k].owed = base T.purse(0) day(.1, 50) T.ok("an old debt is paid back to the dollar, the rent of today by what you have lived", t[k].owed == 0 and T.purse() == base + math.floor(base * .1 + .001), "$" .. T.purse() .. " of " .. base)
  T.slide("Rent each day", 10) base = Q.base(HOMES[4]) t[k].ask, t[k].owed = 100 * math.ceil(6000 / base), 9000 T.purse(0) T.set("rentTotal", 0) day(1, 50)
  T.ok("more than the wallet takes at a time: it goes into the account, and nothing is lost", T.need("rentTotal") > 5000 and T.need("owed", "=estate")[1] ~= nil and T.need("owed", "=estate")[1].sum == T.need("rentTotal"), "$" .. T.need("rentTotal"))
end)
panelCase("the ladder and the parts of town", function()
  begin() at(10, 12) local G = A.steps
  T.ok("the first step names the cheapest room", G.at() == 1 and (select(2, G.next())):find("$1,500", 1, true) ~= nil, select(2, G.next()))
  own("starlet") T.mark() G.check() T.ok("a room: a title", G.at() == 2 and T.sent("title") == 1, tostring(G.at()))
  own("capri") A.loan.capri = {left = 1, days = 1, rate = .006, amount = 1, open = 0, missed = 0} G.check() T.ok("a house: three steps at once, but a mortgage is on it", G.at() == 5, tostring(G.at()))
  A.loan.capri = nil G.check() T.ok("paid off", G.at() == 6, tostring(G.at())) own("canal") G.check() T.ok("three homes let", G.at() == 7, tostring(G.at()))
  own("fairway") G.check() T.ok("the villa: all of it", G.at() == nil and G.next() == nil, "") for k in pairs(owned()) do owned()[k] = nil end T.ok("sold again it stays", G.at() == nil and G.parts() >= 3, tostring(G.parts()))
  T.need("parts", "=steps")["x"] = nil T.ok("the page has every part of town", #T.phone("estate", "goals") >= 7 + 18, tostring(#T.phone("estate", "goals")))
end)

panelCase("a mission, and an older save", function()
  begin(FAULTS, OTHERS) at(20, 12) luck(.5, 99) local L, day = A.looks, T.need("S", "=people").day
  local h = pick("capri") L.book(h, 1) A.hammer.set(pick("canal"), {.6}, 0) own("starlet") A.sale.starlet = {ask = 2, own = true, visit = {day = day(), hour = 12, name = "Test Buyer"}}
  at(21, 20) w.mission = true local E = T.need("E", "=estate") for _ = 1, 3 do T.wait(450) end
  T.ok("a mission in between: all of it is a day later", L.visit() ~= nil and L.visit().day == day() + 1 and A.hammer.lot().day == day() + 1 and A.sale.starlet.visit.day == day() + 1 and L.trust(L.agent(h)) == 50, tostring(L.visit() and L.visit().day - day()))
  T.slide("Rent each day", 2) T.purse(0) T.set("rentDay", 20) at(21, 13) T.wait(5200) local during = T.purse() w.mission = false T.till(5500, function() return T.purse() > 0 end)
  T.ok("noon waits for its end", during == 0 and T.purse() == 50, during .. ", " .. T.purse())
  A.talks.leave(pick("fairway"), 5) A.talks.agree(h, 140000, nil, day() + 3) A.keep.of("starlet").build = {what = "up", firm = 1, till = day() + 3, days = 3} L.order(h)
  at(3, 12) T.emit("player_spawned", {}) T.wait(1700) for _ = 1, 5 do noon() end T.wait(1700)                 -- it looks once in up to 1.4 s
  T.ok("an older save, eighteen days back: no wait gets longer", not A.talks.gone(pick("fairway")) and A.talks.agreed(h) == nil and A.keep.of("starlet").build == nil and L.visit() == nil, tostring(A.talks.gone(pick("fairway"))) .. ", " .. tostring(A.talks.agreed(h)) .. ", " .. tostring(A.keep.of("starlet").build and A.keep.of("starlet").build.till - day()) .. ", " .. tostring(L.visit()))
end)

panelCase("every home against its hours of work", function()
  begin() local low, high, out = 1e9, 0, {}
  for _, h in ipairs(LIST) do local c = A.town.CURVE[h.kind] local v = h.price * (h.worn and .6 or 1) / A.town.WAGE
    if h.price / A.town.WAGE < c[1] or h.price / A.town.WAGE > c[2] then out[#out + 1] = h.id end low, high = math.min(low, v), math.max(high, v) end
  T.ok("each kind keeps to its line of the table", #out == 0, table.concat(out, ", ")) T.value("hours at the start, the cheapest", string.format("%.1f", low)) T.value("hours at the start, the dearest", string.format("%.0f", high))
  T.keep(T.need("earned", "=town")) T.need("earned", "=town").sum, T.need("earned", "=town").s = 0, 0 T.ok("in words", A.town.work(158000) == "About 40 hours of work" and A.town.work(1500) == "Less than an hour of work", A.town.work(158000))
  T.need("earned", "=town").sum, T.need("earned", "=town").s = 22000, 7200 T.ok("by what you really earn", A.town.work(110000) == "About 10 hours of work", A.town.work(110000))
end)

panelCase("every page of the app", function()
  begin(FAULTS, OTHERS) at(10, 15) luck(.5, 99) T.purse(3000, 300000)
  own("capri") own("sandbar") own("starlet") own("crosstown") A.works.crosstown = {done = 1} A.loan.capri = {left = 60000, days = 30, rate = .009, amount = 100000, open = 2500, missed = 3} A.sale.starlet = {ask = 2, offer = 2400, days = 2, cond = "bank", limit = 2500}
  own("sundown") own("harbourdock") own("creekland") own("unitgator") A.grounds.request(pick("harbourdock"), 4) A.grounds.request(pick("sundown"), 1) A.grounds.answer(pick("sundown"), "yes") A.keep.of("creekland").ext = {jetty = true}
  A.keep.of("capri").ext = {studio = true} A.keep.of("capri").up = 1 A.keep.of("capri").wear = 44 A.keep.of("capri").acct = 320 A.keep.setGuests(pick("capri"), 2) A.keep.rent(pick("capri"), 1000) A.keep.post("capri", "Next door", "Hello") A.keep.of("capri").car = {x = 1, y = 1, z = 1}
  T.need("faults", "=looks").capri = {f = {roof = 2, noise = 2}, known = {roof = 1, noise = 1}} A.sales.done(pick("canal"), {sum = 5000, offer = 9000, bank = 4000, fee = 0})
  A.looks.book(pick("canal"), 3) A.talks.agree(pick("canal"), 60000) A.talks.wants(pick("keyhouse"), 1) A.hammer.set(pick("fairway"), {.6}, 0) A.pages.compare("canal") A.pages.compare("fairway")
  local seen, queue, bad, c = {[""] = true}, {""}, {}, 0
  while queue[1] and c < 900 do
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

-- ---- 0.14.0: land, water and air (grounds.lua). Water, boats and slopes are stand-ins
local G = A.grounds
local function land(id) local h = pick(id) owned()[id] = true T.need("empty")[id] = true T.need("paid")[id] = h.price A.keep.of(id).wear = 0 return h end
local function look() G.tick(vh.ticks()) end
local function told() local c, v = T.sent("estate_places") return c, v and v.list or {}, v end
local function swims(yes) w.car = yes w.wet = yes end
local function ground(...)
  begin(...) at(10, 12)
  T.fake("VEHICLE::IS_THIS_MODEL_A_BOAT", function() return w.boat ~= false end) T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return w.wet == true end)
  T.fake("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", function() return w.high or 1 end) T.fake("ENTITY::GET_ENTITY_HEADING", function() return w.turn or 1.5 end)
  T.set("told", nil, "=grounds") T.set("trail", {}, "=grounds") T.set("round", nil, "=grounds") T.set("stars", false, "=grounds") T.set("tellAt", 0, "=grounds")
  for _, x in ipairs({"guests", "cars", "askedAt"}) do x = T.need(x, "=grounds") for k in pairs(x) do x[k] = nil end end
end

panelCase("land, water and air: what there is, and buying it", function()
  ground() luck(.5, 99) local E = T.need("E", "=estate")
  local lands, bad = 0, {}
  for _, h in ipairs(LIST) do if h.land then lands = lands + 1 if not A.ONE[h.kind] or h.r < 20 or (h.fits == nil) ~= (h.kind == "shop" or h.id == "mapleland") then bad[#bad + 1] = h.id end end end
  T.ok("thirty-one places of seven kinds", lands == 31 and #bad == 0 and #A.LANDS == 7, lands .. "; " .. table.concat(bad, ", "))
  T.ok("no home among them, and none of them among the homes", #A.forSale() == homes() and #A.forSale(nil, nil, "land") == 31, #A.forSale() .. " and " .. #A.forSale(nil, nil, "land"))
  local seek = T.need("seek", "=estate") T.keep(seek) seek.kind, seek.budget, seek.sort = 4, 1, 2
  local page = T.phone("estate", "land") T.ok("a list with a filter of its own", item("land", "8 places") ~= nil and item("land", "Abismo Key Ramp") ~= nil and item("land", "Sundown") == nil and item("list", "Abismo Key Ramp") == nil, tostring(page[1].text))
  local a = account(700000) E.buy(pick("sundown")) a.book() settled()
  T.ok("an airfield from the account: yours, and not let", owned().sundown and a.b == 80000 and not T.need("H", "=estate").let(pick("sundown")) and #T.need("H", "=estate").mine() == 0 and #T.need("H", "=estate").all() == 1, A.money(a.b))
  T.ok("the start page: no home, one place", item("", "My homes").right == "0" and item("", "Land, water and air").right == "1" and item("mine", "Sundown") ~= nil, "")
  T.mark() T.emit("places_ask", {}) T.wait(100) local _, sets = T.sent("places") T.ok("on the map under a name of their own", sets.from == "Properties" and #sets.list == 1, tostring(sets.from))
  local h = pick("sundown") stand(h, 5) T.ok("nobody sleeps on a runway", (T.need("nearestOf")(T.need("H", "=estate").mine())) == nil, "")
  E.buy(pick("harbourdock"), 10, nil, {down = .3, rate = .006}) a.book() settled() T.ok("a dock with a mortgage", owned().harbourdock and A.loan.harbourdock ~= nil and A.loan.harbourdock.left == 19600, tostring(A.loan.harbourdock and A.loan.harbourdock.left))
end)

panelCase("where planes and boats stand free of charge", function()
  ground() T.mark() look() T.ok("nothing of yours: not a word", told() == 0, tostring((told())))
  T.emit("estate_places_ask", {}) T.wait(60) local c, list = told() T.ok("asked, with nothing: an empty list", c == 1 and #list == 0, tostring(c))
  local h = land("waxmanberth") T.mark() T.set("tellAt", 0, "=grounds") look() local v c, list, v = told()
  T.ok("a dock is told at once", c == 1 and #list == 1 and list[1].id == "waxmanberth" and list[1].kind == "dock" and list[1].free and #list[1].spots == 2 and list[1].spots[1].size == h.fits and list[1].r == h.r and v.from == "home" and v.who ~= nil, tostring(c))
  T.set("tellAt", 0, "=grounds") look() T.ok("said once", told() == 1, tostring((told())))
  local one, two = list[1].spots[1], list[1].spots[2] T.ok("the second one lies beside the first", A.flat(one, two) >= 14 and A.flat(one, two) <= 40, string.format("%.0f m", A.flat(one, two)))
  stand(h, 8) T.ok("on foot you can't choose a berth", G.why(h, 1) == "Come in a boat, and lie where it should lie", tostring(G.why(h, 1)))
  swims(true) w.ms = 5 T.ok("not while you move", G.why(h, 1) == "Stop first", tostring(G.why(h, 1))) w.ms = 0 T.mark() use("my:waxmanberth", "Berth 1 is here") c, list = told()
  T.ok("in a boat you can, and the others hear of it", c == 1 and math.abs(list[1].spots[1].x - h.x - 8) < .1 and near(list[1].spots[1].h, 1.5) and list[1].spots[1].chosen, tostring(c))
  T.ok("two boats don't lie on one spot", G.why(h, 2) == "Too close to the other one", tostring(G.why(h, 2)))
  stand(h, h.r + 5) T.ok("not outside your ground", G.why(h, 1) == "Not at this place", tostring(G.why(h, 1))) swims(false)
  T.mark() use("my:waxmanberth", "Let it out") c, list = told() T.ok("let out: no longer free for you", c == 1 and #list == 0, tostring(c)) use("my:waxmanberth", "Let it out")
  T.mark() owned().waxmanberth = nil T.set("tellAt", 0, "=grounds") look() c, list = told() T.ok("sold: gone from the list", c == 1 and #list == 0, tostring(c))
  h = land("creekland") T.set("tellAt", 0, "=grounds") look() c, list = told() T.ok("a plot is told, without a berth", list[1].kind == "plot" and #list == 1 and #list[1].spots == 0, tostring(#list))
  A.keep.of("creekland").ext = {jetty = true} T.set("tellAt", 0, "=grounds") look() c, list = told() T.ok("with a jetty it is a dock as well", #list == 2 and list[2].id == "creekland:jetty" and list[2].kind == "dock" and #list[2].spots == 1, tostring(#list))
  T.mark() T.emit("player_spawned", {}) T.till(5000, function() return told() >= 1 and T.sent("my_cars_ask") == 1 end) T.ok("said again after a load", told() >= 1 and T.sent("my_cars_ask") == 1, tostring((told())))
end)

panelCase("a stand for a plane", function()
  ground() local h = land("leonardfield") A.keep.of("leonardfield").ext = {second = true} T.ok("one more with the building", G.count(h) == h.rooms + 1, tostring(G.count(h)))
  for i = 0, 4 do w.at = {x = h.x + i * 5, y = h.y, z = h.z + i * 1.5} look() end
  T.ok("a slope is no stand", G.why(h, 1) == "Too steep here", tostring(G.why(h, 1)))
  T.set("trail", {}, "=grounds") for i = 0, 4 do w.at = {x = h.x + i * 5, y = h.y, z = h.z + i * .1} look() end
  T.ok("flat ground is", G.why(h, 1) == nil, tostring(G.why(h, 1))) w.wet = true T.ok("not in the water", G.why(h, 1) == "Here is water", tostring(G.why(h, 1))) w.wet = false
  w.car, w.high = true, 30 T.ok("not from the air", G.why(h, 1) == "Not in the air", tostring(G.why(h, 1))) w.car, w.high = nil, nil
  T.mark() G.choose(h, 1) T.ok("chosen, with the way you look", A.keep.of("leonardfield").spots["1"].h == 1.5 and T.told("this is the stand now"), T.notices())
  T.ok("somebody can wait where you walked", G.footing(h) ~= nil and A.flat(G.footing(h), w.at) >= 6, "")
  local stood, may, called = nil, true, 0 local S, P, H = T.need("S", "=grounds"), A.P, T.need("H", "=grounds") local was = {S.mayCall, S.called, P.stands}
  S.mayCall, S.called, P.stands = function() return may end, function() called = called + 1 end, function(_, kind, o) stood = kind .. " " .. o.name end T.later(function() S.mayCall, S.called, P.stands = was[1], was[2], was[3] end)
  T.toggle("People at my homes", true) G.request(h, 1) may = false look() T.wait(60) T.ok("they come only when somebody may", stood == nil and called == 0, tostring(stood))
  may = true look() T.wait(60) T.ok("who asks for it stands there, once", stood == "guest A visiting pilot" and called == 1, tostring(stood)) stood = nil look() T.wait(60) T.ok("not twice", stood == nil, tostring(stood)) T.toggle("People at my homes", false)
  T.mark() w.wanted = 1 look() T.ok("stars that begin there are written down, not taken away", A.keep.of("leonardfield").police ~= nil and w.wanted == 1 and item("my:leonardfield", "The police came while") ~= nil, tostring(w.wanted)) w.wanted = 0
end)

panelCase("what stands there", function()
  ground() land("harbourdock") own("capri") local h = pick("capri")
  T.emit("estate_guests", {from = "my-boat", list = {{place = "harbourdock", name = "Second Wind", x = 1, y = 1}, {place = "elsewhere", name = "Not here"}, "rubbish"}})
  T.emit("estate_guests", {from = "my-plane"}) T.emit("my_cars", {from = "market", list = {{id = "a", name = "My Blista", state = "parked", x = h.x + 20, y = h.y}, {id = "b", name = "Far away", state = "parked", x = h.x + 300, y = h.y}, {id = "c", name = "Lost", state = "none"}}}) T.wait(60)
  T.ok("your boat on the page of the dock", item("my:harbourdock", "Second Wind") ~= nil and item("my:harbourdock", "Not here") == nil and G.line(pick("harbourdock")) == "1 of 1 taken", tostring(G.line(pick("harbourdock"))))
  T.ok("your car on the page of the home", item("my:capri", "My Blista") ~= nil and item("my:capri", "Far away") == nil and item("my:capri", "Lost") == nil, "")
  T.ok("no letting while something stands there", item("my:harbourdock", "Let it out").on == nil and G.whyNoLet(pick("harbourdock")) == "Something of yours stands there", tostring(G.whyNoLet(pick("harbourdock"))))
  T.emit("estate_guests", {from = "my-boat", list = {}}) T.wait(60) T.ok("gone again", item("my:harbourdock", "Second Wind") == nil and item("my:harbourdock", "Let it out").on ~= nil, "")
  T.emit("my_cars", {from = "market", list = {}}) T.wait(60)
end)

panelCase("somebody asks for your place", function()
  ground() luck(.5, 99) local h = land("harbourdock") T.slide("Rent each day", 2) T.purse(0)
  T.mark() G.request(h, 2, {limit = 1.3, caught = false, grudge = false}) local a = A.keep.of("harbourdock").ask local sum = a.sum
  T.ok("a letter, and a row where things wait", T.sent("mail") == 1 and item("wait", "Somebody asks for it") ~= nil and sum == 1400, tostring(sum))
  use("ask:harbourdock", "What do you need it for?") T.ok("they tell you", item("ask:harbourdock", "Thirty rods") ~= nil, "") use("ask:harbourdock", "For a quarter more") T.ok("a quarter more, once", a.sum == 1750 and item("ask:harbourdock", "For a quarter more").why ~= nil, tostring(a.sum))
  use("ask:harbourdock", "Yes, you can have it") T.ok("agreed", A.keep.of("harbourdock").ask == nil and A.keep.of("harbourdock").guest ~= nil and item("my:harbourdock", "The angling club") ~= nil, "")
  T.mark() noon() T.till(6000, function() return T.purse() > 0 end) T.ok("paid at noon, and the place has suffered", T.purse() == 1750 and A.keep.of("harbourdock").guest == nil and A.keep.of("harbourdock").wear >= 7 and select(2, T.sent("income")).kind == "rent", "$" .. T.purse())
  G.request(h, 2, {limit = 1.1}) use("ask:harbourdock", "For a quarter more") T.ok("too much: they go", A.keep.of("harbourdock").ask == nil, "")
  G.request(h, 1) at(14, 12) T.set("rentDay", 13) noon() T.ok("no answer: they look elsewhere", A.keep.of("harbourdock").ask == nil, "")
end)

panelCase("guests who say little", function()
  ground() luck(.5, 99) local h = land("harbourdock") T.purse(0)
  G.request(h, 4, {caught = true, grudge = false}) T.mark() G.answer(h, "yes") T.need("nextOwe", "=estate") T.set("nextOwe", 0, "=estate") tick() local _, i = T.sent("income") T.ok("cash at once", T.purse() == 2240 and i.kind == "dirty", "$" .. T.purse())
  T.mark() G.noon() local c, o = T.sent("offence") T.ok("the police find what they left", c == 1 and o.grade == 1 and o.evidence == 40 and A.keep.of("harbourdock").guest == nil, tostring(c))
  A.keep.of("harbourdock").ext = {gate = true} G.request(h, 4, {caught = true}) G.answer(h, "yes") T.mark() G.noon() T.ok("cameras at the gate: nobody blames you", T.sent("offence") == 0 and T.sent("mail") == 1, tostring((T.sent("offence"))))
  G.request(h, 4, {grudge = true}) G.answer(h, "what") T.mark() G.answer(h, "tell") T.ok("you can call the police first", T.sent("deed") == 1 and A.keep.of("harbourdock").ask == nil, "")
  local wear = A.keep.of("harbourdock").wear G.noon() T.ok("somebody holds that against you", A.keep.of("harbourdock").wear >= wear + 15 and A.keep.of("harbourdock").grudge == nil, tostring(A.keep.of("harbourdock").wear))
  A.keep.of("harbourdock").wear = 10 luck(.5, 1) G.noon() T.ok("by chance, at noon", (A.keep.of("harbourdock").ask ~= nil) == ((cfg.rent or 0) > 0), "") T.slide("Rent each day", 2) G.noon() T.ok("with the rents on", A.keep.of("harbourdock").ask ~= nil, "")
end)

panelCase("once round the place", function()
  ground() quick() T.purse(1000) local h = land("creekland") A.keep.of("creekland").wear = 30 stand(h)
  local function go(find) A.keep.of("creekland").walked = nil stand(h) G.round(h, find)
    for i = 1, 3 do stand(h, i % 2 * 26) G.tick(vh.ticks()) local r = T.need("round", "=grounds") if not r or not r.note then return false end T.answer("use") T.till(2500, function() local x = T.need("round", "=grounds") return not x or x.i >= i end) end return true end
  T.mark() T.ok("three looks", go("nothing") and T.need("round", "=grounds") == nil and T.told("all is in order"), T.notices()) T.ok("wear goes down, once a day", A.keep.of("creekland").wear == 22 and G.whyNoRound(h) == "Done for today", tostring(A.keep.of("creekland").wear))
  go("loose") T.wait(60) T.ok("a loose board: a question", T.panel() ~= nil, "") T.answer("fix") T.wait(60) T.ok("mended", T.purse() < 1000 and A.keep.of("creekland").wear == 8, A.keep.of("creekland").wear .. ", $" .. T.purse())
  T.mark() go("bed") T.wait(60) T.answer("gift") T.wait(60) T.ok("something for a stranger", T.sent("deed") == 1 and T.sent("mail") == 1, T.notices())
  A.keep.of("creekland").walked = nil stand(h) G.round(h, "nothing") stand(h, 500) look() T.ok("who walks away ends it", not G.walking(), "")
end)

-- the last one: off in the middle of a sleep, and on again with a home that is no longer for sale in the store
panelCase("an older save: what is undone", function()                -- how a load is told and asked about: parts/car-trade/test.lua
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty)
  local function kinds() local t = {} for i, e in ipairs(R.list) do t[i] = e.kind .. " " .. e.sum end return table.concat(t, ", ") end
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  begin(FAULTS) at(10, 12) luck(.5, 99) empty() T.purse(3000, 1000000)
  A.E.buy(pick("capri"), 20, nil, {down = .3, rate = .006}) settled() T.ok("a home with a mortgage: written down with what you paid", kinds() == "home 47400", kinds())
  undo() T.ok("undone: no home, no mortgage", not owned().capri and A.loan.capri == nil and #R.list == 0 and T.need("paid").capri == nil, kinds())
  own("capri") A.loan.capri = {left = 90000, days = 9, rate = .006, amount = 100000, open = 0, missed = 0} empty()
  T.need("furnish")(T.need("EXTRAS")[5], pick("capri")) use("my:capri", "Pay it off") settled() A.keep.build(pick("capri"), "up", 1) settled()
  T.ok("furniture, the mortgage, builders", kinds() == "change 1000, change 90000, change 12640" and A.loan.capri == nil and A.keep.of("capri").build ~= nil, kinds())
  undo(2) T.ok("only what came after the save", A.loan.capri ~= nil and A.loan.capri.left == 90000 and A.keep.of("capri").build == nil and T.need("extras").capri.safe == true and #R.list == 1, kinds())
  undo() T.ok("the furniture as well", not (T.need("extras").capri or {}).safe and owned().capri == true and #R.list == 0, kinds())
  T.need("extras").capri = {bed = true} A.sale.capri = {ask = 2, offer = 200000, days = 3} A.accept("capri") settled() local sold = #A.sales.sold()
  T.ok("sold", not owned().capri and #R.list == 1 and R.list[1].kind == "sold" and R.list[1].sum < 0, kinds()) undo()
  T.ok("undone: the home, its bed and its mortgage are back", owned().capri == true and T.need("extras").capri.bed and A.loan.capri.left == 90000 and A.sale.capri == nil and #A.sales.sold() == sold - 1, kinds())
  local D = A.decor T.later(function() D.lost("capri") end) D.of("capri").things = {{n = 1, id = "vase", x = 1.0, y = 1.0, z = 0.0, rx = 0.0, ry = 0.0, rz = 0.0, c = 40, p = true}} D.keep("capri") empty()
  D.remember("capri") table.insert(D.of("capri").things, {n = 2, id = "bed", x = 2.0, y = 1.0, z = 0.0, rx = 0.0, ry = 0.0, rz = 0.0, c = 1000, p = false}) D.settleUp("capri") settled()
  T.ok("a bed you placed is written down", kinds() == "change 1000" and D.of("capri").things[2].p, kinds()) undo() T.ok("undone: without it, the vase stays", #D.of("capri").things == 1 and D.of("capri").things[1].id == "vase" and D.bill(D.of("capri")) == 0, #D.of("capri").things)
  A.sale.capri = {ask = 2, offer = 200000, days = 3} A.accept("capri") settled() T.ok("sold with the home", not D.has("capri")) undo() T.ok("undone: its furniture is back", #D.of("capri").things == 1 and D.of("capri").things[1].p, #D.of("capri").things) A.sale.capri = nil
  A.loan.capri = nil empty() T.purse(0, 1000000) A.talks.swap(pick("fairway"), pick("capri")) settled() T.ok("a part exchange is one entry", #R.list == 1 and R.list[1].kind == "swap" and owned().fairway and not owned().capri, kinds()) undo()
  T.ok("undone: the old one for the new one", owned().capri == true and not owned().fairway and T.need("extras").capri.bed, kinds())
end)

panelCase("an older save: a spot of your own and the safe", function()
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty)
  local function undo() for _, e in ipairs(R.list) do e.open, e.unpaid = true, true end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  start() empty() stand(FAR) names = {"The barn"} T.press("Make this spot my home ($5000)") T.wait(100) local spots = T.need("spots")
  T.ok("bought", #spots == 1 and #R.list == 1 and R.list[1].what == "The barn", #R.list .. " entries") undo() T.ok("undone", #spots == 0, #spots .. " spots")
  names = {"The barn"} T.press("Make this spot my home ($5000)") T.wait(100) empty() T.mark() T.press("Sell this home") T.wait(100) T.ok("sold", #spots == 0 and #R.list == 1 and R.list[1].sum < 0, T.notices()) undo()
  T.ok("yours again, where it was, with its name", #spots == 1 and spots[1].name == "The barn" and math.abs(spots[1].x - FAR.x) < 1, #spots .. " spots")
  T.need("furnish")(T.need("EXTRAS")[5], spots[1]) empty() T.purse(3000) T.slide("Safe: how much at a time", 1000) T.press("Put money in") T.press("Put money in") T.press("Take money out") T.wait(50)
  T.ok("in and out of the safe", T.need("safe") == 1000 and #R.list == 3 and R.list[3].sum == -1000, "$" .. T.need("safe")) undo() T.ok("undone: as before", T.need("safe") == 0 and #R.list == 0, "$" .. T.need("safe"))
end)

-- The furnishings of the Sandbar House (furnish.lua). Its rooms are a stand-in: a list of sets that are on, and whether they are loaded
local SETS, READY = "INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE", "INTERIOR::IS_INTERIOR_READY"
local FOUND = {0x0AE34898, 0x6F28399C, 0x7AA45A39, 0x8ABF9B13, 0x91CB497A, 0x9C561616, 0xC1EA589D, 0xDFF8C222}      -- as the game has it
local function house()
  begin() at(10, 12) quick()
  local F, r = A.furnish, {on = {}, id = 521729, ready = true, turned = 0}
  for _, s in ipairs(FOUND) do r.on[s] = true end
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", function() return r.id end)
  T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", function(i) r.pin = i end) T.fake("INTERIOR::UNPIN_INTERIOR", function() r.pin = nil end)
  T.fake(READY, function() return r.ready end)
  T.fake(SETS, function(_, s) return r.on[s] == true end)
  T.fake("INTERIOR::ACTIVATE_INTERIOR_ENTITY_SET", function(_, s) if s ~= r.stuck then r.on[s] = true end r.turned = r.turned + 1 end)
  T.fake("INTERIOR::DEACTIVATE_INTERIOR_ENTITY_SET", function(_, s) r.on[s] = nil r.turned = r.turned + 1 end)
  T.fake("PHYSICS::ACTIVATE_PHYSICS", nil) T.fake("ENTITY::SET_ENTITY_VELOCITY", nil)
  local function none() F.again() for k in pairs(T.need("rooms", "=furnish")) do T.need("rooms", "=furnish")[k] = nil end end
  none() T.later(none)
  function r.go() for _, v in pairs(T.need("seen", "=furnish")) do v.next = 0 end F.tick(vh.ticks()) T.till(9000, function() return not T.need("busy") end) T.wait(60) end
  function r.is(list, not_)                                  -- exactly these are on, and the five every house has
    local want, c, bad = {}, 0, {}
    for _, s in ipairs(list) do if not (not_ and not_[s]) then want[s] = true end end
    for s in pairs(want) do if not r.on[s] then bad[#bad + 1] = string.format("%08X off", s) end end
    for s in pairs(r.on) do if not want[s] then bad[#bad + 1] = string.format("%08X on", s) end end
    return #bad == 0, table.concat(bad, ", ")
  end
  function r.like(id) local l = {} for _, s in ipairs(T.need("ALWAYS", "=furnish")) do l[#l + 1] = s end for _, s in ipairs(T.need("LOOK", "=furnish")[id][5]) do l[#l + 1] = s end return r.is(l) end
  return pick("sandbar"), F, r
end
local LOOTED = {[0x6F28399C] = true}

panelCase("the Sandbar House: choosing a furnishing", function()
  local h, F, r = house() T.purse(200000)
  T.ok("for sale: it says that you can choose", item("h:sandbar", "Furnishing of your choice") ~= nil and item("h:keyhouse", "Furnishing of your choice") == nil)
  stand(h) T.press("Buy the home I am standing at") settled()
  T.ok("bought", owned().sandbar == true, T.notices()) r.go()
  T.ok("nothing is touched before you choose", r.turned == 0 and r.is(FOUND), tostring(r.turned))
  T.ok("the page of the home leads there", item("my:sandbar", "Furnishing").open == "furn:sandbar" and item("my:sandbar", "Furnishing").sub == "As you found it")
  T.ok("seven to choose from, one is there", #F.LOOKS == 7 and item("furn:sandbar", "As you found it").right == "here now" and item("furn:sandbar", "Family home").right == "$9,800")
  stand(FAR) T.purse(20000, 60000) T.mark() use("furn:sandbar", "Studio of an artist") settled()
  T.ok("chosen from afar: paid, and nothing happens yet", F.at(h) == "artist" and r.turned == 0 and T.told("done when you come"), T.notices()) r.go()
  T.ok("not from far away", r.turned == 0 and r.pin == nil)
  stand(h, 90) r.ready = false r.go() T.ok("near: the house is asked for, and waited for", r.pin == r.id and r.turned == 0)
  r.ready = true r.go() local ok, why = r.like("artist") T.ok("the studio stands before you are there", ok and w.went == nil, why)
  local c = r.turned r.go() r.go() T.ok("then it is left alone", r.turned == c, tostring(r.turned - c))
  r.on = {} for _, s in ipairs(FOUND) do r.on[s] = true end r.go() ok, why = r.like("artist") T.ok("the game has built it anew: set again", ok, why)
  T.ok("yours for good, changing costs the movers", item("furn:sandbar", "Studio of an artist").right == "here now" and item("furn:sandbar", "As you found it").right == "$250")
  stand(FAR) r.go() T.ok("away: the game may forget the rooms", r.pin == nil)
  T.ok("half of it counts for the price", F.worth(h) == 4100, "$" .. F.worth(h))
end)

panelCase("the Sandbar House: with you inside, and sold again", function()
  local h, F, r = house() own("sandbar") T.purse(0, 100000)
  stand(h) w.inside = r.id w.phone = 1 T.mark() use("furn:sandbar", "Family home") T.later(function() w.phone = nil end) settled() local from = w.minute
  T.ok("at home: the movers wait for the phone", T.told("put your phone away"), T.notices()) r.go() T.ok("nothing moves before", r.turned == 0 and w.went == nil)
  w.phone = nil r.go() local ok, why = r.like("family")
  T.ok("behind a dark screen", ok and w.dark == 0, why) T.ok("you stand at the door meanwhile", w.went ~= nil and math.abs(w.went.x + 2682.33) < .1 and w.held == false, w.went and tostring(w.went.x))
  T.ok("three hours", w.minute - from == 180, tostring(w.minute - from))
  T.purse(0, 100000) use("furn:sandbar", "As you found it") settled() r.go() ok, why = r.is(FOUND, LOOTED) T.ok("as you found it, without the cash and the pills", ok, why)
  T.purse(0, 249) T.ok("not without the money", (function() T.mark() use("furn:sandbar", "Family home") return T.told("Not enough") end)(), T.notices())
  T.purse(0, 100000) r.stuck = 0x6B90BCCA use("furn:sandbar", "Family home") settled() w.inside = 0 for _ = 1, 7 do r.go() end
  local before = r.turned r.stuck = nil T.wait(100) F.tick(vh.ticks()) T.ok("a set that does not follow is not asked for ever", r.turned == before, tostring(r.turned - before))
  r.go() ok, why = r.like("family") T.ok("but once more later", ok, why)
  w.mission = true A.tick(vh.ticks() + 5000) w.mission = false
  for _, v in pairs(T.need("seen", "=furnish")) do v.tries = 4 end T.need("lose")(h) r.go() r.go() ok, why = r.is(FOUND) T.ok("sold: as it was before you came, all of it", ok and next(T.need("rooms", "=furnish")) == nil and r.pin == nil, why)
  own("sandbar") T.ok("bought again: nothing is left of it", F.at(h) == "found" and not F.got(h, "family"))
end)

panelCase("the Sandbar House: a door that stays shut, an older save", function()
  local h, F, r = house() own("sandbar") stand(h) T.fakeVh("phone_open", function(app, path) w.opened = app .. " " .. path return true end)
  w.doors = {{id = 9, x = h.x, y = h.y, z = h.z, locked = true, lockable = true}}
  T.ok("a door with a lock that stays locked", F.shut(h) and not F.within(h)) F.through(h) T.wait(100) T.till(9000, function() return not T.need("busy") end)
  T.ok("in", w.went ~= nil and math.abs(w.went.y + 5941.82) < .1, w.went and tostring(w.went.y)) w.inside = r.id F.through(h) T.wait(100) T.till(9000, function() return not T.need("busy") end)
  T.ok("and out again", math.abs(w.went.y + 5940.43) < .1, tostring(w.went.y)) w.doors[1].locked = false T.ok("an open one: you walk", not F.shut(h))
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty) empty()
  w.inside = 0 stand(FAR) T.purse(0, 100000) use("furn:sandbar", "Plain and tidy") settled()
  T.ok("the furnishing is one entry of what you paid", #R.list == 1 and R.list[1].kind == "change", tostring(#R.list))
  for _, e in ipairs(R.list) do e.open, e.unpaid = true, true end T.emit("purchases_answer", {how = "undo"}) T.wait(100)
  T.ok("an older save: chosen and paid is undone", F.at(h) == "found" and not F.got(h, "plain"), F.at(h))
end)

-- The same with the real house: every furnishing once, four pictures of each, and at the end everything as it was. Outside the game with the stand-in.
panelCase("the Sandbar House: another room of the game takes the orders", function()
  local h, F, r = house() T.purse(200000)
  local wrong, touched = 514001, 0                 -- what the game answered for the place on 2026-12-25; the rooms you stand in had another number
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", function() return wrong end)
  T.fake(SETS, function(i, s) return i == r.id and r.on[s] == true end)
  T.fake("INTERIOR::ACTIVATE_INTERIOR_ENTITY_SET", function(i, s) if i == r.id then r.on[s] = true else touched = touched + 1 end end)
  T.fake("INTERIOR::DEACTIVATE_INTERIOR_ENTITY_SET", function(i, s) if i == r.id then r.on[s] = nil else touched = touched + 1 end end)
  stand(h) T.press("Buy the home I am standing at") settled()
  T.purse(0, 100000) local no = use("furn:sandbar", "Family home") settled() T.ok("chosen", F.at(h) == "family", tostring(no) .. " " .. T.notices()) w.inside = 0 r.go()
  local ok, why = r.is(FOUND) T.ok("from outside: the wrong room is left alone", touched == 0 and ok, touched .. " orders, " .. why)
  w.inside = r.id r.go() ok, why = r.like("family") T.ok("inside: your room is known, and furnished", ok and touched == 0, why)
  w.inside = 0 for _ = 1, 3 do r.go() end
  use("furn:sandbar", "As you found it") settled() r.go() ok, why = r.is(FOUND, LOOTED) T.ok("known again from outside", ok and touched == 0, why)
end)
panelCase("the Sandbar House, for real", function()
  local h, F, r = nil, A.furnish, nil
  local function N(name, ...) return vh.native(name, ...) end
  local me = N("PLAYER::PLAYER_PED_ID")
  if not me or not T.rehearsal and N("PED::IS_PED_ON_FOOT", me) ~= true then return T.skip("the Sandbar House, for real", "you are not on foot") end
  local R, seen, rooms = F.HOUSES.sandbar, T.need("seen", "=furnish"), T.need("rooms", "=furnish")
  local function near(p, q) return math.abs(p.x - q.x) + math.abs(p.y - q.y) < 1 end
  if T.rehearsal then
    h, F, r = house()
    local function go(_, to) w.went, w.at = to, {x = to.x, y = to.y, z = to.z} w.inside = near(to, R.inside) and r.id or 0 end
    T.fake(GOTO, go) T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", go)
  else h = pick("sandbar") end
  local from, cam = N(COORDS, me, true), nil
  local mine, state = owned().sandbar, A.keep.of("sandbar")
  local look, looks = state.look, state.looks
  T.later(function()
    if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) end
    owned().sandbar, state.look, state.looks = mine, look, looks
    N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, from, false, false, false, 0.0) N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
  end)
  local function pause(ms) if not T.rehearsal then T.wait(ms) end end
  local function put(p) N("ENTITY::FREEZE_ENTITY_POSITION", me, true) N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, p, false, false, false, 0.0) end
  local function view(name, a, b)
    if not T.rehearsal then
      if not cam then
        cam = N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
        N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 65.0) N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
      end
      N("CAM::SET_CAM_COORD", cam, {x = a[1], y = a[2], z = a[3]}, false) N("CAM::POINT_CAM_AT_COORD", cam, {x = b[1], y = b[2], z = b[3]})
      T.wait(500)
    end
    T.shot(name)
  end
  local function stands(ms) local v return T.till(ms, function() if T.rehearsal then F.tick(vh.ticks()) end v = seen.sandbar return v ~= nil and v.right == true and not T.need("busy") end) == true end
  -- from the street: how far away the game knows the house, and whether it is changed before you are there
  owned().sandbar, state.look, state.looks = true, "empty", {empty = true}
  put({x = R.out.x + 42, y = R.out.y + 74, z = R.out.z + 20}) pause(300)
  local began = vh.ticks() local far = stands(12000)
  T.value("changed from 85 m away", far and string.format("after %d ms", vh.ticks() - began) or "not within 12 s")
  put({x = R.out.x, y = R.out.y, z = R.out.z + 1}) pause(300) T.till(8000, function() return N("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", me) == true end)
  local close = stands(12000)
  T.game("the rooms are swept out when you stand at the door", close) pause(4500)
  view("house-outside", {-2678.37, -5933.04, 8.07}, {-2682.42, -5940.86, 7.07})
  local list = {} for _, d in ipairs(vh.has("doors_near") and vh.doors_near(R.out.x, R.out.y, R.out.z, 14) or {}) do list[#list + 1] = string.format("%.1f m %s, %s", d.far, d.lockable and "with a lock" or "without a lock", d.locked and "locked" or "open") end
  T.value("doors of the house", #list > 0 and table.concat(list, "; ") or "none") T.value("the front door stays shut", tostring(F.shut(h)))
  local was = rooms.sandbar and rooms.sandbar.was or {}
  T.value("sets that were on before", tostring(#was))
  -- 2026-12-25, first run: every set "stood" and no picture showed one, because another room of the game took the orders. So the room you stand in is read
  local function here(id)
    local i, on, all = N("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) or 0, {}, 0
    if T.rehearsal then return true, "" end
    for _, s in ipairs(F.LOOKS[1][1] == id and was or T.need("ALWAYS", "=furnish")) do on[s] = true end
    for _, l in ipairs(F.LOOKS) do if l[1] == id then for _, s in ipairs(l[5] or {}) do on[s] = true end end end
    on[0x6F28399C] = nil                           -- cash and pills are never put back while it is yours
    local bad = 0
    for s in pairs(on) do all = all + 1 if N(SETS, i, s) ~= true then bad = bad + 1 end end
    return i ~= 0 and all > 0 and bad == 0, string.format("room %d, %d of %d sets on", i, all - bad, all)
  end
  N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
  F.through(h) T.wait(200) T.till(15000, function() return not T.need("busy") end) pause(1200)
  local p = N(COORDS, me, true)
  T.game("you stand in the house", F.within(h) and math.abs(p.z - R.inside.z - 0.95) < 0.6, string.format("%.2f %.2f %.2f", p.x, p.y, p.z))
  for _, l in ipairs(T.rehearsal and {F.LOOKS[1], F.LOOKS[#F.LOOKS]} or F.LOOKS) do
    state.look, state.looks[l[1]], seen.sandbar = l[1], true, nil
    local t = vh.ticks()
    local ok = stands(15000) pause(700)
    T.game(l[2] .. ": it stands, with you inside", ok and F.within(h), string.format("%d ms", vh.ticks() - t))
    local fits, what = here(l[1]) T.game(l[2] .. ": in the room you stand in", fits, what)
    p = N(COORDS, me, true)
    T.game(l[2] .. ": you stand on the floor", math.abs(p.z - R.inside.z - 0.95) < 0.6, string.format("%.2f", p.z))
    view("house-" .. l[1] .. "-living", {-2682.63, -5941.43, 7.57}, {-2686.58, -5946.21, 6.67}) view("house-" .. l[1] .. "-kitchen", {-2684.84, -5944.55, 7.57}, {-2686.85, -5939.97, 6.77})
    view("house-" .. l[1] .. "-bed-large", {-2691.96, -5940.89, 7.67}, {-2696.4, -5941.03, 6.37}) view("house-" .. l[1] .. "-bed-small", {-2693.04, -5939.14, 7.67}, {-2693.88, -5935.33, 6.37})
  end
  if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) cam = nil end
  F.through(h) T.wait(200) T.till(15000, function() return not T.need("busy") end) pause(1200)
  T.game("out at the door again", not F.within(h))
  owned().sandbar = nil                            -- as if sold: the house gets its old things back
  local back = T.till(12000, function() if T.rehearsal then F.tick(vh.ticks()) end return rooms.sandbar == nil end)
  T.game("sold: as it was before", back == true and #was > 0, #was .. " sets")
end)

-- ---- the audit of 2026-12: what a load, a mission, a cell, a full wallet and two lists under one name did
panelCase("the furnishing of a house and the furniture you can see keep a list each", function()
  local h, F, r = house() own("sandbar") T.purse(0, 100000)
  local store = T.need("_ENV").vh.store
  local was, wasHouse = store.get("rooms", nil), store.get("house_was", nil)
  T.later(function() if was ~= nil then store.set("rooms", was) else store.delete("rooms") end if wasHouse ~= nil then store.set("house_was", wasHouse) else store.delete("house_was") end end)
  store.set("rooms", {t9 = {style = 1, x = 1, y = 2, z = 3, h = 0}})      -- furniture you paid for, at another home (people.lua, since 1.0.0)
  stand(h, 90) use("furn:sandbar", "Family home") settled() r.go() r.go()
  T.ok("how the house was is written down", T.need("rooms", "=furnish").sandbar ~= nil)
  local kept = store.get("rooms", {})
  T.ok("the furniture you bought elsewhere is still kept", type(kept.t9) == "table" and kept.t9.style == 1, vh.json.encode(kept))
  T.ok("the house has a list of its own", type(store.get("house_was", {}).sandbar) == "table" and kept.sandbar == nil)
end)
panelCase("going home: not out of a mission, not out of a cell", function()
  start() buy(1) T.purse(1000) stand(HOMES[1], 12000) T.toggle("Going home is a taxi ride", false)
  w.mission = true w.went = nil T.mark() T.press("Go home (nearest of mine)") T.wait(600)
  T.ok("a mission: you stay, and it says why", w.went == nil and T.sent("going_home") == 0 and T.told("not in a mission"), T.notices()) w.mission = nil
  T.emit("custody", {on = true, place = "x"}) T.wait(60) T.mark() T.press("Go home (nearest of mine)") T.wait(600)
  T.ok("held by the police: you stay", w.went == nil and T.sent("going_home") == 0 and T.told("police hold you"), T.notices())
  local adds = T.called("CLOCK::ADD_TO_CLOCK_TIME") T.mark() T.press("Sleep now") T.wait(600)
  T.ok("and no sleep that moves the clock in a cell", T.told("Sleep: not while the police hold you") and not T.need("busy") and T.called("CLOCK::ADD_TO_CLOCK_TIME") == adds, T.notices())
  T.emit("custody", {on = false}) T.wait(60) T.press("Go home (nearest of mine)") T.till(9000, function() return w.went ~= nil and not T.need("busy") end)
  T.ok("free again: home", w.went ~= nil)
end)
panelCase("a reminder that pays into a full wallet", function()
  start() clockworks() buy(4) T.slide("Burglars, chance a day", 0) stand(FAR)
  local k, t = HOMES[4].id, T.need("tenants", "=people")
  t[k] = {name = "Test Tenant", job = "a nurse", income = 2, noise = 1, rely = 3, ask = 100, owed = 300, days = 0}
  T.purse(20000, 500) T.fakeVh("cash_add", function() return false, "your wallet is full" end) luck(.5, 1) T.mark() Q.remind(k)
  T.ok("the debt is settled, and it is said", t[k].owed == 0 and T.told("pays what was open"), "owed $" .. tostring(t[k].owed) .. "; " .. T.notices())
  local E = T.need("E", "=estate") T.till(20000, function() T.set("nextOwe", 0, "=estate") E.tick(vh.ticks()) local c, b = T.purse() return c + b >= 20800 end)
  local c, b = T.purse() T.ok("and the $300 are yours: in the account", c + b == 20800, "$" .. c .. " and $" .. b)
end)
panelCase("a buyer at the door who dies, and one a load takes away", function()
  begin(FAULTS) at(10, 12) local X, h = A.sales, own("capri") T.toggle("People at my homes", true)
  local stands, made = A.P.stands, nil A.P.stands = function(_, _, o) made = o return {ped = 1} end T.later(function() A.P.stands = stands end)
  local function visit() A.sale.capri = nil X.start("capri", 2) A.sale.capri.visit = {day = T.need("S", "=people").day(), hour = 12, name = "Test Buyer"} made = nil luck(.5, 50) stand(h, 4) X.tick() T.wait(100) return made end
  if not visit() then return T.fail("the buyer stands at the door", "nobody was asked for") end
  T.mark() made.gone("dead") T.ok("dead: no offer from them, and no visit", A.sale.capri.offer == nil and A.sale.capri.visit == nil and T.told("will not buy"), T.notices())
  visit() made.gone("the game was loaded") T.ok("a load: no offer, they come again", A.sale.capri.offer == nil and A.sale.capri.visit ~= nil and not A.sale.capri.visit.met)
  made = nil X.tick() T.wait(100) T.ok("and there they are", made ~= nil)
  made.gone("time") T.ok("they looked round alone: an offer", A.sale.capri.offer ~= nil and A.sale.capri.visit == nil)
end)

-- ---------------------------------------------------------------- motel rooms for a day (motels.lua)
local function motel(id)                                     -- before its door, with a door and a room that are made up
  start(true)
  local M, r = T.need("A", "=estate").motels, nil
  for _, x in ipairs(M.ROOMS) do if x.id == id then r = x end end
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", function() return w.room or 0 end)
  T.set("my", nil, "=motels") T.set("loaded", -1e9, "=motels") M.again() T.set("loaded", -1e9, "=motels")
  T.later(function() T.set("my", nil, "=motels") T.set("opened", nil, "=motels") vh.store.delete("motel") end)
  w.room, w.doors = 77, {{id = 900, x = r.x, y = r.y, z = r.z + 1, locked = true, lockable = true}}
  function w.before(by) w.inside = 0 w.at = {x = r.x - r.ix * (by or 1), y = r.y - r.iy * (by or 1), z = r.z + 1.0} M.tick() end
  function w.within() w.inside = 77 w.at = {x = r.x + r.ix * 2, y = r.y + r.iy * 2, z = r.z + 1.0} M.tick() end
  function w.asks(what) local p = T.panel() return p ~= nil and (p.text == what or p.name == what) and p or nil end
  function w.shut(i) return T.panel().options[i].why ~= "" end
  return M, r, w.doors[1]
end

panelCase("a motel room: at the door, paid, inside, and over", function()
  local M, r, door = motel("bigday105")
  T.purse(1000, 5000)
  w.before(20) T.ok("not from across the yard", not w.asks("Rent this room"))
  w.within() T.ok("nor from behind the wall", not w.asks("Rent this room"))
  w.before() local p = w.asks("Rent this room")
  T.ok("the key at the door says the price", p and p.options[1].right == "$60", p and p.options[1].right)
  T.mark() T.answer("use") T.wait(50)
  T.ok("in cash or from the account", w.asks("Big Day Motel, 105") and #T.panel().options == 2 and not w.shut(1) and not w.shut(2))
  T.answer("cash") T.wait(50)
  T.ok("paid, and it is yours for a day", T.purse() == 940 and M.mine() == r and M.left() == 1440, "$" .. T.purse())
  w.before() T.ok("its door opens", not door.locked)
  door.locked = true w.before() T.ok("also when the game locks it again", not door.locked)
  T.ok("no second room is offered", not w.asks("Rent this room"))
  w.within() T.ok("inside: what you can do there", w.asks("Your room") ~= nil)
  T.answer("use") T.wait(50)
  local o = T.panel().options T.ok("sleep, shower, clothes, another night", #o == 4 and o[1].id == "rest" and not w.shut(1) and o[2].id == "shower" and o[3].id == "clothes" and o[4].right == "$60")
  T.answer("shower") T.wait(200) T.till(6000, function() return not T.need("busy") end) T.ok("the shower works, without a home of yours", T.sent("washed") > 0, T.notices())
  quick() w.within() T.answer("use") T.wait(50) T.mark() T.answer("rest")
  T.wait(200) T.till(12000, function() return not T.need("busy") end) T.wait(200)
  local _, s = T.sent("slept") T.ok("you sleep in it as at home", s and s.place == "motel" and s.good == 1, s and s.place)
  T.ok("and that was part of the day", M.left() < 1440 and M.left() > 0, tostring(M.left()))
  T.mark() w.minute = w.minute + M.left() - 30 w.within() w.within() T.ok("told an hour before", T.told("one more hour"), T.notices())
  T.mark() w.minute = w.minute + 40 w.within() w.within()
  T.ok("over, while you are inside: said once, and nobody is locked in", T.told("Your time is up") and not door.locked and M.mine() == r, T.notices())
  T.answer("use") T.wait(50) T.ok("then only another night is left", w.shut(1) and w.shut(2) and not w.shut(4))
  T.answer(nil, "closed") T.mark() w.before(3)
  T.ok("outside: locked, and yours no more", door.locked and M.mine() == nil and T.told("locked again"), T.notices())
  w.before() T.ok("and it is to let again", w.asks("Rent this room") ~= nil)
end)

windowCase("a motel room, as windows", function()
  local M, r, door = motel("bigday105") T.purse(1000, 5000) while T.panel() do T.answer(nil) end
  if T.screen() then T.screen_close("closed") end      -- while another window is up the next question comes as a panel
  local function words() return (select(2, T.screen(T.screen() or "none", ""))) or "" end
  local function press(text) for _, i in ipairs((T.screen(T.screen() or "none", "")) or {}) do if i.text == text and i.on and not i.why then i.on() T.wait(60) return true end end end
  w.before() T.answer("use") T.wait(50) local s = words() T.shot("motel room to let")
  T.ok("the price, what is in your wallet and in the account", s:find("A night; $60", 1, true) and s:find("In your wallet; $1,000", 1, true) and s:find("Account $5,000", 1, true), s)
  T.screen_close("closed") T.ok("Esc takes nothing", T.purse() == 1000 and M.mine() == nil and T.screen() == nil)
  w.before() T.answer("use") T.wait(50) T.ok("paid in cash", press("Pay in cash") and T.purse() == 940 and M.mine() == r and T.screen() == nil, T.purse())
  w.within() T.answer("use") T.wait(50) s = words() T.shot("your motel room")
  T.ok("inside: how long it is still yours", s:find("Yours for; 24 h 00 min", 1, true) and s:find("Take a shower", 1, true), s)
  T.screen_close("closed") w.minute = w.minute + 1450 w.within() T.answer("use") T.wait(50) s = words()
  T.ok("the time is up: only another night", s:find("Your time is up", 1, true) and not press("Sleep") and press("One more night") and T.purse() == 880, s)
end)

panelCase("a motel room: from the account, one more night, too little money", function()
  local M, r, door = motel("easyinn")
  T.purse(10, 5000) w.before() T.answer("use") T.wait(50)
  T.ok("too little cash is said", w.shut(1) and not w.shut(2))
  T.answer("bank") settled() T.wait(100)
  T.ok("from the account", M.mine() == r and select(2, T.purse()) == 4960 and T.purse() == 10, tostring(select(2, T.purse())))
  w.within() T.answer("use") T.wait(50) T.answer("more") settled() T.wait(100)
  T.ok("one more night: two days", M.left() == 2880, tostring(M.left()))
  w.within() T.answer("use") T.wait(50) T.ok("no third one in advance", w.shut(4)) T.answer(nil, "closed")
  T.purse(500, 5000) w.minute = w.minute + 5000 stand(FAR) M.tick() T.ok("over while you are far away", M.mine() == nil and T.told("time is up"), T.notices())
  T.purse(0, 0) w.before() T.answer("use") T.wait(50) T.ok("without any money nothing can be chosen", w.shut(1) and w.shut(2)) T.answer(nil, "closed")
  T.fakeVh("bank_take", function() return true, "asked" end) T.purse(0, 5000) w.before() T.answer("use") T.wait(50) T.mark() T.answer("bank")
  T.wait(100) T.ok("until the bank has booked it, it is not yours", M.mine() == nil and door.locked) T.set("till", vh.ticks() + 100, "=estate") settled()
  T.ok("a payment that never comes: no room", M.mine() == nil and T.told("did not book"), T.notices())
end)

panelCase("a motel room: when none is let", function()
  local M, r, door = motel("velvetpalm")
  local function offered() w.before() return w.asks("Rent this room") ~= nil end
  T.purse(1000, 1000) T.ok("as a rule it is", offered())
  w.mission = true T.ok("not in a mission", not offered()) w.mission = false
  w.wanted = 1 T.ok("not with the police behind you", not offered()) w.wanted = 0
  w.car = true T.ok("not from a car", not offered()) w.car = nil
  door.locked = false T.ok("not when the door is open: somebody else has it", not offered()) door.locked = true
  door.lockable = false T.ok("not without a lock", not offered()) door.lockable = true
  w.room = 0 T.ok("not when the game has no room there", not offered()) w.room = 77
  local asked = false                                         -- the one after the list of people is somebody else than you
  T.fakeVh("nearby_people", function() asked = w.people ~= nil return w.people or {} end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() if asked then asked = false return 77 end return w.inside end)
  T.mark() w.people = {vh.native("PLAYER::PLAYER_PED_ID")} T.ok("not when somebody is in it", not offered() and T.told("somebody is in this room"), T.notices()) w.people = nil
  T.toggle("Motel rooms to let", false) T.ok("not when it is switched off", not offered()) T.toggle("Motel rooms to let", true)
  T.ok("and then again", offered())
  T.answer("use") T.wait(50) T.answer("cash") T.wait(50) w.before() T.ok("rented", M.mine() == r and not door.locked)
  M.postpone() T.ok("a mission begins: the door is the game's again", door.locked and M.mine() == r) w.before() T.ok("and yours after it", not door.locked)
  T.emit("door_set", {id = "900", locked = true}) T.wait(60) door.locked = true w.before() T.ok("locked by yourself: it stays shut", door.locked)
  T.emit("door_set", {id = "900", locked = false}) T.wait(60) w.before() T.ok("until you open it", not door.locked)
  local left = M.left() w.minute = w.minute - 300 w.before() T.ok("the clock set back by hand: the rest of the time stays", M.mine() == r and M.left() == 1440, tostring(M.left()))
  M.again() w.minute = w.minute - 300 w.before() T.ok("an older save: it was never rented", M.mine() == nil and door.locked)
  w.before() T.answer("use") T.wait(50) T.answer("cash") T.wait(50) w.inside = 77 w.within() w.wanted = 1 T.set("stars", false, "=estate") T.need("E", "=estate").police(vh.ticks())
  T.ok("stars that begin in your room go", w.wanted == 0)
  T.ok("the app lists all five, nearest first", #T.phone("estate", "motels") == #M.ROOMS + 2 and item("", "Motel rooms").right == "yours", tostring(#T.phone("estate", "motels")))
end)

-- ---------------------------------------------------------------- shelter.lua: the shelter, the animals at a home, and what the yard brings
local function zoo(id)                                       -- a home of yours and a small world in which every animal stands where it was sent
  start(true)
  local A = T.need("A", "=estate") local G, z = A.shelter, {at = {}, made = {}, go = {}, sent = 0}
  T.keep(cfg) cfg.animals, cfg.animals_in, cfg.animals_far, cfg.animals_yard = true, 1, 60, false
  local h = pick(id) owned()[id] = true
  T.need("doors")[id] = {x = h.x, y = h.y, z = h.z}
  local state = T.need("state", "=keep") state[id] = nil
  T.later(function() G.sendAll("the test is over") state[id] = nil w.mission = nil end)
  T.fake(COORDS, function(e) return z.at[tostring(e)] or w.at end)
  local spawn = T.need("_ENV").vh.spawn_ped
  T.fakeVh("row_state", function() return true, not z.locked end)
  T.fakeVh("spawn_ped", function(m, p, a) local e = not z.none and spawn(m, p, a) or nil if e then z.made[#z.made + 1] = e z.at[tostring(e)] = {x = p.x, y = p.y, z = p.z} end return e end)
  local delete = T.need("_ENV").vh.delete z.deleted = {} T.fakeVh("delete", function(e) z.deleted[tostring(e)] = true return delete(e) end)
  T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS", function(e, to) if z.at[tostring(e)] then z.sent = z.sent + 1 z.go[tostring(e)] = to if not z.stuck then z.at[tostring(e)] = {x = to.x, y = to.y, z = to.z} end end end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return z.dead ~= nil and tostring(e) == z.dead or w.dead or false end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", function() return false end)
  T.fake("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", function() return 1.0 end) T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return false end)
  T.fake("PED::IS_PED_SHOOTING", function() return z.shot or false end) T.fake("MISC::HAS_BULLET_IMPACTED_IN_AREA", function() return z.bullet or false end)
  local S = T.need("S", "=people") local engaged = S.engaged S.engaged = function() end T.later(function() S.engaged = engaged end)
  function z.one() for _, l in pairs(G.live()) do if l.q then return l end end end
  function z.come(n) return T.till(3000, function() T.set("nextAt", 0, "=shelter") G.tick(vh.ticks()) return z.count() >= (n or 1) end) == true end
  function z.try() for _ = 1, 3 do T.set("nextAt", 0, "=shelter") G.tick(vh.ticks()) T.wait(60) end end      -- it would come now, if it might
  function z.count() local c = 0 for _, l in pairs(G.live()) do if l.q and not l.q.over then c = c + 1 end end return c end
  function z.adopt(sp) for _, s in ipairs(G.SPECIES) do if s.id == sp then local why = G.whyNot(h, s) if why then return why end G.take(h, s) T.till(9000, function() return not T.need("deal", "=estate") end) end end end
  return G, h, z, S, state
end

panelCase("the shelter", function()
  local G, h, z, S, state = zoo("capri")
  local pets, yard, ids, bad = 0, 0, {}, {}
  for _, s in ipairs(G.SPECIES) do
    if s.kind == "pet" then pets = pets + 1 else yard = yard + 1 end
    if ids[s.id] or s.price < 1 or s.meal < 1 then bad[#bad + 1] = s.id end ids[s.id] = true
    for _, l in ipairs(s.looks) do if not l[2]:find("^cr[abmr]_%w+_%w+_[mf]_%d%d$") then bad[#bad + 1] = l[2] end end
    for _, p in ipairs({s.night or "sit", s.eats or "sit", table.unpack(s.rest or {})}) do if not S.poses[p] then bad[#bad + 1] = p end end
  end
  T.ok("dog, cat and at least eleven more; hen, cock, turkey, peacock, deer for the yard", pets >= 13 and ids.dog and ids.cat and ids.hen and ids.cock and ids.turkey and ids.peacock and ids.deer and #bad == 0, pets .. " and " .. yard .. "; " .. table.concat(bad, ", "))
  T.ok("cow, goat, sheep, pig, dodo, cockatoo and tortoise; the boar comes last", ids.cow and ids.goat and ids.sheep and ids.pig and ids.dodo and ids.cockatoo and ids.tortoise and G.SPECIES[#G.SPECIES].id == "boar")
  local lost = {} for _, s in ipairs(G.SPECIES) do for _, l in ipairs(s.looks) do if not S.model(l[2]) then lost[#lost + 1] = l[2] end for _, no in ipairs({"legendary", "rare", "runaway", "ufo", "mutated", "bedazzled", "dtchdt"}) do if l[2]:find(no, 1, true) then lost[#lost + 1] = l[2] end end end end
  T.ok("the menu knows every model, and none is one of a kind", #lost == 0, table.concat(lost, ", "))
  T.ok("its row on the page of the home", item("my:capri", "Animals") ~= nil and item("my:capri", "Animals").right == "none")
  T.ok("the shelter lists the pets", item("shelter:pet:capri", "Rabbit") ~= nil and item("shelter:pet:capri", "Horse") == nil and item("shelter:pet:capri", "Rabbit").sub:find("In testing") ~= nil and not item("shelter:pet:capri", "Dog").sub:find("In testing"))
  local name = item("adopt:rabbit:capri", "Name") if name.kind == "input" then name.on("Hoppel\n") else names[1] = "Hoppel" name.on() end
  T.ok("the name is yours to choose", item("adopt:rabbit:capri", "Name").value == "Hoppel" or item("adopt:rabbit:capri", "Name").right == "Hoppel")
  use("adopt:rabbit:capri", "Look")
  T.purse(500, 5000) use("adopt:rabbit:capri", "Take it in") settled()
  local a = G.list("capri")[1]
  T.ok("paid, and it is yours", T.purse() == 440 and #G.list("capri") == 1 and a.sp == "rabbit" and a.name == "Hoppel" and a.look == 2, "$" .. T.purse())
  T.ok("one pet in each home, as it is set", z.adopt("cat") ~= nil and #G.list("capri") == 1)
  cfg.animals_in = 3 T.ok("three are the most", z.adopt("cat") == nil and z.adopt("rat") == nil and z.adopt("mouse") ~= nil and #G.list("capri") == 3, #G.list("capri"))
  T.purse(3, 0) cfg.animals_in = 9 T.ok("never more than three, whatever the setting says", z.adopt("mouse") ~= nil)
  T.purse(100000)
  local flatHome for _, x in ipairs(LIST) do if x.kind == "flat" or x.kind == "room" then flatHome = x break end end
  T.ok("no horse in a flat", G.may(flatHome, "yard") ~= nil and G.may(flatHome, "pet") == nil, flatHome.id)
  local plot for _, x in ipairs(LIST) do if x.kind == "plot" then plot = x break end end
  owned()[plot.id] = true T.need("empty")[plot.id] = true
  T.ok("a plot of land: the yard, no pets", G.may(plot, "yard") == nil and G.may(plot, "pet") ~= nil and item("my:" .. plot.id, "Animals") ~= nil)
  T.need("empty")[plot.id] = nil T.ok("not while it is let out", G.may(plot, "yard") ~= nil)
  T.ok("give one away", use("animal:1:capri", "Give it away") == nil and #G.list("capri") == 2 and T.phone("estate", "animal:1:capri")[1].text:find("not live here") ~= nil)
  T.mark() T.need("estate").lost("capri") T.ok("the home is sold: none stays behind", #G.list("capri") == 0 and T.told("new places for your animals"), T.notices())
  owned().capri = nil T.ok("and the page says so", T.phone("estate", "animals:capri")[1].text:find("not yours") ~= nil)
end)

panelCase("animals at a home", function()
  local G, h, z, S = zoo("capri") local tick = function() G.tick(vh.ticks()) end
  T.purse(100000) z.adopt("rabbit") local a = G.list("capri")[1] a.trait = "calm"
  stand(FAR) z.try() T.ok("far away there is none", z.count() == 0)
  stand(h, 5) w.mission = true z.try() T.ok("none in a mission", z.count() == 0) w.mission = nil
  w.wanted = 1 z.try() T.ok("none comes with the police behind you", z.count() == 0) w.wanted = 0
  T.mark() z.come() T.ok("you come home: it is there", z.count() == 1)
  local l = z.one() local e = l.q.ped
  T.till(400, function() return T.sent("person_held") > 0 end) T.ok("nobody can hurt it, and no mod takes it for a wild one", (T.last("ENTITY::SET_ENTITY_INVINCIBLE", 2)) == 1 and T.sent("person_held") > 0, tostring(T.last("ENTITY::SET_ENTITY_INVINCIBLE", 2)))
  for _ = 1, 30 do l.till = 0 tick() end
  local far = 0 for _ = 1, 60 do l.till = 0 tick() far = math.max(far, S.far(z.at[tostring(e)], h)) end
  T.ok("it walks about, and never leaves its place", z.sent > 5 and far <= 8.1, string.format("%d walks, %.1f m", z.sent, far))
  z.at[tostring(e)] = {x = h.x + 20, y = h.y, z = h.z} l.state, l.till = "rest", 0 tick() T.ok("20 m away: it is led back", l.state == "back" and S.far(z.go[tostring(e)], h) < 0.1, l.state)
  w.at = {x = h.x + 12, y = h.y, z = h.z} T.press("Call my animals") tick() T.ok("called, it comes", l.state == "come" and z.go[tostring(e)].x == h.x + 12, l.state)
  tick() T.ok("and stays with you a while", l.state == "by", l.state)
  T.mark() z.bullet = true T.wait(300) z.bullet = false T.ok("a shot close by: it runs", l.state == "flee", l.state)
  l.till = 0 tick() T.ok("and comes back", l.state == "back" and S.far(z.go[tostring(e)], h) < 0.1, l.state)
  w.minute = 10 * 1440 + 23 * 60 l.state, l.till = "rest", 0 z.at[tostring(e)] = {x = h.x + 1, y = h.y, z = h.z} tick() T.ok("at night it keeps to its place", l.state == "sleep", l.state)
  w.minute = 10 * 1440 + 12 * 60
  cfg.animals = false tick() T.wait(60) T.ok("switched off: gone at once, still yours", z.count() == 0 and z.deleted[tostring(e)] and #G.list("capri") == 1)
  cfg.animals = true z.come() T.ok("and on again", z.count() == 1)
  w.mission = true T.wait(1300) T.ok("a mission begins: gone", z.count() == 0) w.mission = nil z.come()
  stand(h, 400) tick() T.ok("you go: gone", z.count() == 0) stand(h, 5) z.come()
  T.mark() z.dead = tostring(z.one().q.ped) T.till(4000, function() return a.vet ~= nil end) z.dead = nil
  T.ok("should it die: it is at the vet's", a.vet ~= nil and z.count() == 0 and T.told("at the vet's"), T.notices()) z.try() T.ok("and not here meanwhile", z.count() == 0)
  w.minute = w.minute + 1441 z.come() T.ok("back after a day", z.count() == 1 and a.vet == nil)
  a.vet = S.minute() + 90000 T.ok("an older save makes no wait longer", item("animals:capri", a.name).sub:find("vet") == nil and a.vet == nil)
  S.clear("load", "stay") G.again() z.come() z.try() T.ok("after a load there is one, not two", z.count() == 1)
  local first = tostring(z.one().q.ped) S.clear("the game was loaded", "stay") z.come() local next_ = tostring(z.one().q.ped) T.ok("a death or another character: the old one does not stay beside it", z.deleted[first] and z.count() == 1, first)
  G.again() z.come() z.try() T.ok("and the new one is not forgotten", z.count() == 1 and (tostring(z.one().q.ped) == next_ or z.deleted[next_] == true))
  G.sendAll("test") z.none = true z.try() T.ok("the game makes none: nothing breaks, and the app says so", z.count() == 0 and item("animals:capri", a.name).sub:find("Could not come") ~= nil, item("animals:capri", a.name).sub) z.none = nil
  local spot = {x = h.x + 9, y = h.y, z = h.z} w.at = spot use("animals:capri", "Their place is here") T.ok("a place you choose", G.centre(h, "pet").x == spot.x)
  w.car = true T.ok("not from a car", G.whyNoPlace(h, "pet") ~= nil) w.car = nil stand(FAR) T.ok("not from far away", G.whyNoPlace(h, "pet") ~= nil)
end)

panelCase("you and your animals, and the eggs", function()
  local G, h, z, S = zoo("capri")
  T.purse(100000) z.adopt("rabbit") local a = G.list("capri")[1] stand(h, 5) z.come()
  local l = z.one() T.purse(100) T.mark()
  T.ok("the key beside it", T.panel() ~= nil and T.panel().text == a.name, T.panel() and T.panel().text) T.answer("use") T.wait(60) T.answer("stroke") T.wait(60)
  local c, calm = T.sent("calm") T.ok("stroking calms you", c == 1 and calm.by == 0.1, tostring(c)) G.stroke(l) T.ok("once a minute", T.sent("calm") == 1)
  T.mark() G.feed("capri", a) T.ok("it is not hungry yet", T.purse() == 100 and T.told("not hungry"), T.notices())
  w.minute = w.minute + 3 * 1440 T.ok("three days later it is", (G.mood(a)) == "hungry") T.mark() G.feed("capri", a) T.ok("fed", T.purse() == 98 and (G.mood(a)) == "full" and T.sent("expense") == 1, "$" .. T.purse())
  w.minute = w.minute + 30 * 1440 T.ok("a month without food: hungry, no more than that", #G.list("capri") == 1 and a.vet == nil and (G.mood(a)) == "hungry")
  T.purse(0, 0) T.mark() G.feed("capri", a) T.ok("no money, no food", T.told("no food"), T.notices()) T.purse(100000)
  if G.may(h, "yard") then return T.fail("a house has a yard", G.may(h, "yard")) end
  for _ = 1, 6 do z.adopt("hen") end for _, x in ipairs(G.list("capri")) do x.came = true end T.ok("six in the yard", #G.list("capri") == 7 and z.adopt("cock") ~= nil, #G.list("capri"))
  T.ok("they wait until they have a place", G.centre(h, "yard") == nil and item("animals:capri", "Not chosen") == nil and G.centre(h, "pet") ~= nil) G.place(h, "yard") T.ok("now they have one", G.centre(h, "yard") ~= nil)
  T.mark() G.noon() T.ok("switched off: no eggs", T.sent("groceries") == 0) cfg.animals_yard = true G.noon()
  local n, v = T.sent("groceries") T.ok("six hens, six eggs for the kitchen", n == 1 and v.where == "home" and v.list[1].id == "eggs" and v.list[1].n == 6, n) G.noon() T.ok("once a day", T.sent("groceries") == 1)
  w.minute = w.minute + 5 * 1440 T.mark() G.noon() T.ok("hungry hens lay none", T.sent("groceries") == 0)
  use("animals:capri", "Feed them") G.noon() T.ok("fed again, they do", T.sent("groceries") == 1)
  T.emit("home_things", {home = "capri", pets = {{x = h.x + 2, y = h.y, z = h.z}}}) T.wait(60) T.ok("a bowl and a basket stand there", item("animals:capri", "Bowl and basket") ~= nil) T.emit("home_things", {home = "capri", pets = 0}) T.wait(60) T.ok("and are gone", item("animals:capri", "Bowl and basket") == nil)
end)

panelCase("an animal that never comes", function()
  local G, h, z, S = zoo("capri") stand(h, 5)
  local clock, skip = T.need("_ENV").vh.ticks, 0
  T.fakeVh("ticks", function() return clock() + skip end)
  local function try(ms)                                     -- MS later it is tried once more
    skip = skip + (ms or 61000) T.set("nextAt", 0, "=shelter") G.tick(vh.ticks()) T.wait(60)
  end
  local function whole() return (T.purse()) + (select(2, T.purse())) end
  local function paidBack(sum) return T.till(20000, function() return whole() == sum end) == true end
  T.purse(1000, 5000) z.locked = true
  T.ok("spawning is switched off: it says so before you pay", (item("adopt:cow:capri", "Take it in").why or ""):find("experimental library spawning") ~= nil, item("adopt:cow:capri", "Take it in").why)
  for _, s in ipairs(G.SPECIES) do if s.id == "rabbit" then G.take(h, s) end end T.wait(200) T.ok("and nothing is taken", whole() == 6000 and #G.list("capri") == 0, "$" .. whole())
  z.locked, z.none = nil, true
  z.adopt("rabbit") T.ok("paid", whole() == 5940 and #G.list("capri") == 1, "$" .. whole())
  z.locked = true for _ = 1, 15 do try() end T.ok("switched off later: it waits, and no time counts", #G.list("capri") == 1 and G.list("capri")[1].miss == nil) z.locked = nil
  T.mark() for _ = 1, 9 do try() end T.ok("nine minutes: still yours", #G.list("capri") == 1 and not T.told("back at the shelter"), #G.list("capri"))
  for _ = 1, 3 do try() end T.ok("ten minutes beside its place: back at the shelter, and it says so", #G.list("capri") == 0 and T.told("back at the shelter"), T.notices())
  T.ok("all of the money comes back", paidBack(6000), "$" .. whole())
  z.adopt("rabbit") T.mark() for i = 1, 2 do try(3600000) w.minute = w.minute + 1440 end T.ok("two days: still yours", #G.list("capri") == 1 and G.list("capri")[1].miss.days == 2)
  try(3600000) T.ok("the third day: back at the shelter", #G.list("capri") == 0 and T.told("back at the shelter"), T.notices()) T.ok("the money, too", paidBack(6000), "$" .. whole())
  z.adopt("rabbit") for _ = 1, 4 do try() end z.none = nil try() local a = G.list("capri")[1] T.ok("it comes after all: the count is over", a.came == true and a.miss == nil and z.count() == 1)
  G.sendAll("test") z.none = true for _ = 1, 15 do try() end T.ok("one that was here once is never given up", #G.list("capri") == 1 and whole() == 5940, "$" .. whole())
end)

-- ---------------------------------------------------------------- who lives with you (resident.lua). The body, its place and what you see are made up
local BODY, REAL                                              -- two people who stand in for them: unseen, and every order to them is taken by the test
local function lodge(who)                                    -- Jason at Bayside, which is theirs together; nothing holds them back, you look the other way
  local at = vh.native(COORDS, vh.native("PLAYER::PLAYER_PED_ID"), true)
  local function stranger() local p = vh.spawn_ped(vh.find_model("a_m_y_aa_streetwear_casual_mixed_mid_00"), at, 0) if p then vh.native("ENTITY::SET_ENTITY_VISIBLE", p, false) T.later(function() vh.delete(p) end) end return p end
  BODY, REAL = stranger(), stranger()
  start() buy(2) T.toggle("People at my homes", true)
  local R, S, my = T.need("R", "=resident"), T.need("S", "=resident"), T.need("my", "=resident")
  T.keep(R) T.keep(S) T.keep(my)
  T.later(function() T.set("q", nil, "=resident") T.set("panel", nil, "=resident") T.set("visit", nil, "=resident") T.set("broken", nil, "=resident") T.set("lastWho", nil, "=resident")
    T.set("quietTill", vh.ticks() + 30000, "=resident") T.set("fact", {}, "=resident") T.set("things", {}, "=resident") T.set("badSeat", 0, "=resident") T.set("shutAt", nil, "=resident") T.later(function() T.need("save", "=resident")() end) end)
  for k in pairs(my) do my[k] = nil end
  my.k, my.did, my.told, my.played, my.wished = T.need("keyOf")(HOMES[2]), {}, {}, {jason = true, lucia = true}, nil
  w.who, w.where, w.sees, w.places, w.real, w.dark, w.body = who or "jason", "kitchen", false, {}, nil, 0, nil
  S.who = function() return w.who end S.mayCall = function() return false end S.room = function() return 3 end
  R.now = function() return my.off == S.day() and "out" or w.where end
  T.fake(COORDS, function(e) return e == BODY and w.body or e == REAL and w.away or w.at end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= BODY or w.body ~= nil end)
  T.fake("PLAYER::VI_GET_SECONDARY_PLAYER_PED", function() return w.real end)
  T.fake("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS", function() return w.change or false end)
  T.fake("CAM::IS_SCREEN_FADED_OUT", false)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", function() return w.sees end)
  T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function() return w.hit or false end)
  T.fake("PED::IS_PED_SHOOTING", false) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false)
  T.fake("PED::IS_PED_USING_SCENARIO_HASH", function() return not w.falls end) T.fake("PED::IS_PED_USING_ANY_SCENARIO", false)
  for _, name in ipairs({"ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "PED::SET_PED_KEEP_TASK", "ENTITY::SET_ENTITY_INVINCIBLE", "WEAPON::SET_CURRENT_PED_WEAPON", "ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY",
    "ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", "TASK::TASK_GO_TO_COORD_ANY_MEANS", "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "TASK::TASK_START_SCENARIO_AT_POSITION", "TASK::TASK_START_SCENARIO_IN_PLACE_HASH", "TASK::TASK_WANDER_STANDARD",
    "TASK::CLEAR_PED_TASKS"}) do T.fake(name, function() end) end
  T.fakeVh("world_to_screen", function() if w.sees then return 0.5, 0.5 end end)
  T.fakeVh("places_near", function() return w.places end)
  T.fakeVh("outfit", function() return {pieces = w.naked and 0 or 5} end)
  T.fakeVh("model_key", function(e) return e == BODY and 1 or e == REAL and T.need("S", "=resident").model("player_story000_00") or 2 end)
  T.fakeVh("spawn_ped", function(key, at) w.spawned = (w.spawned or 0) + 1 w.key = key w.body = {x = at.x, y = at.y, z = at.z} return BODY end)
  T.fakeVh("delete", function(e) if e == BODY then w.body = nil w.gone = (w.gone or 0) + 1 end return true end)
  T.fakeVh("release", function(e) if e == BODY then w.released = (w.released or 0) + 1 end return true end)
  T.fakeVh("take_back", function(e) if e == BODY then w.back = true end return true end)
  for k, v in pairs({q = false, panel = false, visit = false, making = false, broken = false, alone = false, shutAt = false}) do T.set(k, v or nil, "=resident") end
  T.set("lastWho", w.who, "=resident") T.set("quietTill", 0, "=resident") T.set("nextTry", 0, "=resident") T.set("nextLook", 0, "=resident") T.set("fact", {}, "=resident") T.set("things", {}, "=resident") T.set("badSeat", 0, "=resident")
  stand(HOMES[2], 3) T.mark()
  return R, S, my
end
local function body() return T.get("q", "=resident") end
local function shown() T.toggle("Show them in the house", true) T.till(4000, function() return body() ~= nil end) return body() end

panelCase("who lives here: the key", function()
  local R, S, my = lodge()
  my.k = nil stand(HOMES[2]) T.press("Give the other one a key to this home")
  T.ok("Jason is played: Lucia has the key", my.k == "bayside" and T.told("Lucia has a key now"), T.notices())
  T.ok("the page says where she is", T.says("Lives with you") == "Lucia, in the kitchen", T.says("Lives with you"))
  T.ok("the app says it, too", item("who:bayside", "Move out") ~= nil and item("who:bayside", "Lucia, in the kitchen") == nil)
  w.who = "lucia" T.ok("Lucia is played: it is Jason", R.other() == "jason" and R.text():find("Jason") ~= nil, R.text())
  w.who = "you" T.ok("a costume: nobody", R.other() == nil and R.text():find("cannot tell") ~= nil, R.text()) w.who = "jason"
  buy(4) stand(HOMES[4]) T.press("Give the other one a key to this home") T.ok("one home at a time", my.k == T.need("keyOf")(HOMES[4]) and not R.lives(HOMES[2]), my.k)
  my.played.lucia = nil T.ok("never played: not here", R.why() == "Play Lucia once first", R.why()) my.played.lucia = true
  T.mark() T.press("Move out: take the key back") T.ok("moved out", my.k == nil and T.told("gave the key back"), T.notices())
  for _, i in ipairs({1, 3}) do buy(i) stand(HOMES[i]) T.press("Give the other one a key to this home") T.ok(HOMES[i].name .. " belongs to the story", my.k == nil and T.told("belongs to the story"), T.notices()) end
end)

panelCase("who lives here: notes and messages", function()
  local R, S, my = lodge()
  T.toggle("Show them in the house", false) T.wait(1200)
  T.ok("off: a word through the door, nobody stands there", T.told("I am in the kitchen") and not w.spawned, T.notices())
  local k, e = T.sent("calm") T.ok("coming home is good for the nerves", k == 1 and e.by > 0, k)
  stand(FAR) T.wait(600) stand(HOMES[2], 3) T.mark() T.wait(1500) T.ok("in and out: said once", not T.told("I am in the kitchen") and T.sent("calm") == 0, T.notices())
  my.heard, w.where = nil, "out" T.set("visit", nil, "=resident") T.mark() T.wait(1200) T.ok("not at home: a note on the door", T.told("A note on the door") and T.told("Lucia") and T.sent("calm") == 0, T.notices())
  my.heard, w.where = nil, "bed" T.set("visit", nil, "=resident") T.mark() T.wait(1200) T.ok("at night: asleep", T.told("I am asleep"), T.notices())
  T.mark() T.press("Talk to whoever lives with you") T.ok("and no talk", T.told("Asleep. Try after six") and T.get("panel", "=resident") == nil, T.notices())
  for what, f in pairs({["a mission"] = function(on) w.mission = on end, ["a mission nobody can tell"] = function(on) T.fakeVh("mission", function() if on then return nil end return w.mission or false end) end, ["a change of character"] = function(on) w.change = on end,
    ["the real one near by"] = function(on) w.real, w.away = on and REAL or nil, on and {x = w.at.x + 100, y = w.at.y, z = w.at.z} or nil end, ["a second body of theirs"] = function(on) w.people = on and {REAL} or nil end}) do
    my.heard, w.where = nil, "kitchen" T.set("visit", nil, "=resident") T.set("nextLook", 0, "=resident") f(true) T.mark() T.wait(1500)
    T.ok(what .. ": silence", not T.told("Lucia"), T.notices()) f(false) T.set("quietTill", 0, "=resident") T.set("nextLook", 0, "=resident") T.set("alone", nil, "=resident")
  end
end)

panelCase("who lives here: the day", function()
  local R, S, my = lodge() local place = R.place
  local seen, out = {}, 0
  for d = 1, 40 do for _, h in ipairs({7, 11, 15, 18, 21}) do local p = place(d, h, false) seen[p] = true if p == "out" then out = out + 1 end if place(d, h, false) ~= p then T.fail("the same hour, the same place") end end end
  T.ok("kitchen, sofa, outside and out", seen.kitchen and seen.sofa and seen.outside and seen.out and not seen.bed) T.ok("out now and then, not all the time", out > 20 and out < 100, out .. " of 200")
  local wetOutside, night = false, true for d = 1, 40 do for h = 0, 23 do if place(d, h, true) == "outside" then wetOutside = true end if (h < 6 or h == 23) and place(d, h, false) ~= "bed" then night = false end end end
  T.ok("never outside in the rain", not wetOutside) T.ok("asleep from eleven to six", night)
  my.off = 5 T.ok("sent away: out all day", place(5, 12, false) == "out" and place(5, 2, false) == "out")
end)

panelCase("who lives here: in person", function()
  local R, S, my = lodge()
  w.sees = true T.toggle("Show them in the house", true) T.wait(3000) T.ok("never while you look there", not w.spawned)
  w.sees = false T.set("quietTill", vh.ticks() + 2500, "=resident") T.set("nextTry", 0, "=resident") T.wait(1200) T.ok("not before the time is up", not w.spawned)
  T.till(6000, function() return body() ~= nil end)
  local q = body() T.ok("then they are there", q ~= nil and w.spawned == 1, w.spawned) if not q then return end
  T.ok("the look of Lucia, a body of ours", w.key == S.model("player_story000_00")) T.ok("nothing can happen to them, no weapon", T.last("ENTITY::SET_ENTITY_INVINCIBLE", 2) == 1 and T.last("WEAPON::SET_CURRENT_PED_WEAPON", 2) == 0x5595784F, tostring(T.last("ENTITY::SET_ENTITY_INVINCIBLE", 2)) .. " " .. tostring(T.last("WEAPON::SET_CURRENT_PED_WEAPON", 2)))
  T.ok("at least three metres from you", math.sqrt((w.body.x - w.at.x) ^ 2 + (w.body.y - w.at.y) ^ 2) >= 3)
  T.mark() q.till = 0 T.wait(1200) T.ok("they walk to the next place", T.called("TASK::TASK_GO_TO_COORD_ANY_MEANS") == 1 and q.walk ~= nil, T.called("TASK::TASK_GO_TO_COORD_ANY_MEANS"))
  local to = R.spots(HOMES[2], "kitchen")[q.i].at w.body = {x = to.x, y = to.y, z = to.z} T.wait(700) T.ok("and stay there", q.walk == nil and q.till > vh.ticks())
  w.at = {x = to.x + 2, y = to.y, z = to.z} q.near, q.facing, T.need("visit", "=resident").greeted = nil, nil, nil T.mark() T.wait(700) T.ok("near them: they turn to you and greet", T.called("TASK::TASK_TURN_PED_TO_FACE_ENTITY") == 1 and T.told("Lucia"), T.called("TASK::TASK_TURN_PED_TO_FACE_ENTITY") .. " " .. T.notices())
  T.mark() T.emit("home_things", {home = my.k, seats = {{x = to.x + 1, y = to.y, z = to.z, h = 1.5}, {x = "?"}, 7}, beds = {{x = to.x, y = to.y + 1, z = to.z, h = 0.5}}, pets = 1}) w.where = "sofa" T.wait(700)
  local spots = R.spots(HOMES[2], "sofa") T.ok("a sofa of yours comes first, nonsense is left out", spots[1].seat == true and spots[2] and not spots[2].seat, #spots)
  w.body = {x = to.x + 1, y = to.y, z = to.z} q.walk = nil q.i, q.till, q.near = 0, 0, true q.facing = nil T.wait(1300) T.ok("they sit down on it", T.called("TASK::TASK_START_SCENARIO_AT_POSITION") >= 1, T.called("TASK::TASK_START_SCENARIO_AT_POSITION"))
  w.falls = true q.proof = vh.ticks() T.wait(700) T.ok("the seat does not hold them: they stand", T.get("badSeat", "=resident") == 1) T.ok("the bed is known, too", R.spots(HOMES[2], "bed")[1].bed == true)
end)

panelCase("who lives here: when they go", function()
  local R, S, my = lodge()
  local function again() w.sees, w.mission, w.change, w.hit, w.wanted, w.naked, my.off = false, false, false, false, 0, false, nil w.who = "jason" T.set("lastWho", "jason", "=resident") stand(HOMES[2], 3)
    T.set("quietTill", 0, "=resident") T.set("nextTry", 0, "=resident") T.set("alone", nil, "=resident") T.set("nextLook", 0, "=resident") w.gone, w.released = 0, 0 T.set("visit", nil, "=resident")
    T.set("quietTill", 0, "=resident") return T.till(4000, function() return body() ~= nil end) and body() end
  T.toggle("Show them in the house", true)
  local function waits() return T.get("quietTill", "=resident") - vh.ticks() end
  for _, c in ipairs({{"a mission", function() w.mission = true end}, {"a change of character", function() w.change = true end}, {"another one is played", function() w.who = "lucia" end}}) do
    if again() then w.sees = true c[2]() T.wait(700) T.ok(c[1] .. ": gone at once, also in view", body() == nil and w.gone == 1 and w.released == 0, w.gone) T.ok(c[1] .. ": nobody for half a minute", waits() > 28000, waits()) else T.fail(c[1], "nobody came") end
  end
  again() w.real, w.away = REAL, {x = w.at.x + 90, y = w.at.y, z = w.at.z} T.wait(2600) T.ok("the real one comes near: gone at once", body() == nil and w.gone == 1) w.real, w.away = nil, nil
  for _, c in ipairs({{"the police are after you", function() w.wanted = 2 end}, {"you drive away", function() w.at.x = w.at.x + 70 end}, {"switched off", function() T.toggle("Show them in the house", false) end}, {"moved out", function() R.moveOut("moved out") end}, {"sold", function() T.need("lose")(HOMES[2]) end}}) do
    if not again() then T.fail(c[1], "nobody came") else
      w.sees = true c[2]() T.wait(1600) T.ok(c[1] .. ": they walk off, and stay while you look", body() ~= nil and body().leaving ~= nil and w.gone == 0, body() and body().leaving)
      w.sees = false T.wait(700) T.ok(c[1] .. ": gone when you do not", body() == nil and w.gone == 1 and w.released == 0, w.gone)
      T.toggle("Show them in the house", true) my.k = "bayside" if not owned().bayside then T.purse(100000) buy(2) end
    end
  end
  again() w.sees = true T.mark() w.hit = true T.wait(700) T.ok("you hit them: a word, and out for the day", T.told("I am out for today") and my.off == S.day() and body() and body().leaving ~= nil, T.notices())
  w.hit, w.sees = false, false T.wait(700) T.set("quietTill", 0, "=resident") T.set("nextTry", 0, "=resident") T.wait(1500) T.ok("nobody comes back that day", body() == nil)
  again() S.clear("the game was loaded", "stay") T.ok("a load: they do not stay in the world", body() == nil and w.back == true and w.gone == 1, w.gone)
  T.set("quietTill", 0, "=resident") T.emit("player_spawned") T.wait(100) T.ok("after a load nobody for half a minute", waits() > 28000, waits())
  w.naked = true again() w.naked = true T.set("broken", nil, "=resident")
  w.places = {{shut = true}} T.set("shutAt", nil, "=resident") local before = w.spawned T.wait(1500) T.ok("a door the story keeps shut: nobody is shown", w.spawned == before) w.places = {}
end)

panelCase("who lives here: no clothes, no figure", function()
  local R = lodge() w.naked = true T.toggle("Show them in the house", true) T.till(4000, function() return T.get("broken", "=resident") ~= nil end) T.wait(100)
  T.ok("taken away again, only words from now on", body() == nil and w.gone == 1 and R.whyNotShown() == "The game gives them no clothes", R.whyNotShown())
  w.naked = false T.set("broken", nil, "=resident") T.set("quietTill", 0, "=resident") T.set("nextTry", 0, "=resident") T.till(4000, function() return body() ~= nil end) w.real = BODY T.set("nextLook", 0, "=resident") T.wait(1200)
  T.ok("the game takes ours for its own: gone, and never again", body() == nil and w.gone == 2 and R.whyNotShown() ~= nil, R.whyNotShown()) w.real = nil
end)

panelCase("who lives here: a talk", function()
  local R, S, my = lodge() T.toggle("Show them in the house", false) quick() my.did.home = S.day()
  local function ask(id) T.press("Talk to whoever lives with you") local p = T.panel() if p then T.answer(id) T.wait(60) end return p end
  T.mark() local p = ask("chat") T.ok("a talk with choices", p ~= nil and #p.options >= 6, p and #p.options) T.ok("they answer", T.told("Lucia"), T.notices()) T.ok("good for the nerves", T.sent("calm") >= 1, T.sent("calm"))
  local n = T.sent("calm") ask("chat") T.ok("once a day", T.sent("calm") == n)
  T.toggle("Cook from my larder", false) T.mark() T.press("Talk to whoever lives with you") T.ok("no kitchen: no meal", T.panel().options[2].why == "There is no kitchen here", T.panel().options[2].why) T.answer("bye")
  T.need("extras").bayside = {kitchen = true} T.mark() ask("eat") T.wait(300) local k, fed = T.sent("fed") T.ok("a meal together", k == 1 and fed.food > 0 and my.did.eat == S.day(), k)
  local at = w.minute T.mark() ask("film") T.till(9000, function() return not T.need("busy") end) T.wait(100) T.ok("a film: two hours nearly, and calm", w.minute - at == 110 and T.sent("calm") >= 1, w.minute - at)
  ask("quiet") T.ok("quiet for three hours", my.quiet == S.minute() + 180, my.quiet)
  ask("off") T.ok("the place to yourself, until tomorrow", my.off == S.day() and R.text() == "Lucia, not at home", R.text())
  w.minute = w.minute + 1440 T.ok("the next day they are back", R.now() == "kitchen") w.mission = true T.mark() T.press("Talk to whoever lives with you") T.ok("not in a mission", T.get("panel", "=resident") == nil, T.notices())
end)

panelCase("who lives here: what they say", function()
  local R, S, my = lodge() local L = R.LINES
  for _, who in ipairs({"jason", "lucia"}) do for what in pairs(L.jason) do if not L[who][what] then T.fail(who .. " has no line", what) end end end
  T.mark() T.emit("storm_state", {state = "on"}) T.wait(50) T.ok("the storm first", R.chat(HOMES[2]) == L.lucia.storm) T.emit("storm_state", {state = "off"}) T.wait(50)
  T.emit("deed", {what = "rescue", points = 5, seen = "witness"}) T.wait(50) T.ok("what people tell about you", R.chat(HOMES[2]) == L.lucia.rescue)
  T.emit("deed", {what = "theft", points = -9, seen = "nobody"}) T.wait(50) T.ok("what nobody saw nobody tells", R.chat(HOMES[2]) ~= L.lucia.trouble)
  my.told = {} T.set("fact", {}, "=resident") T.ok("an empty home", R.chat(HOMES[2]) == L.lucia.bare) local a, b = R.chat(HOMES[2]), R.chat(HOMES[2]) T.ok("then they take turns", a ~= b, a)
  T.ok("nothing is said twice in a row the next day", (function() w.minute = w.minute + 1440 return R.chat(HOMES[2]) ~= L.lucia.bare end)())
end)

panelCase("who lives here: a wish", function()
  local R, S, my = lodge() T.toggle("Show them in the house", false) T.wait(1200) T.ok("just moved in: no wish", my.wish == nil and my.wished == S.day())
  local real, b, needs = vh.better, {}, true for k, v in pairs(type(real) == "table" and real or {}) do b[k] = v end
  b.running = function(id) if id == "needs" then return needs end return real and real.running and real.running(id) end T.fakeVh("better", b)
  local function home(days) w.minute = w.minute + 1440 * days my.heard = nil T.set("visit", nil, "=resident") T.mark() T.wait(1200) end
  home(1) T.ok("not the next day", my.wish == nil) home(2) T.ok("after three days there is one", my.wish ~= nil, my.wish and my.wish.id) if not my.wish then return end
  needs = false my.wish = {id = "shop", day = S.day(), n = 0} T.purse(500) T.mark() R.ACTS.shop(HOMES[2]) T.wait(60) T.ok("without the part Needs nobody takes money for a kitchen", T.purse() == 500 and T.sent("groceries") == 0 and T.told("switch on the part Needs"), "$" .. T.purse()) needs = true
  my.wish = {id = "shop", day = S.day(), n = 0} T.purse(500) T.press("Talk to whoever lives with you") T.mark() T.answer("shop") T.wait(100)
  local k, g = T.sent("groceries") T.ok("you give the money, the larder is filled", T.purse() < 500 and k == 1 and g.where == "home" and #g.list == 3 and my.wish == nil, "$" .. T.purse()) T.ok("they are glad", T.told("Real food"), T.notices())
  my.wish = {id = "shop", day = S.day(), n = 0} T.emit("groceries", {list = {}, where = "home"}) T.wait(50) T.ok("or you do the shopping yourself", my.wish == nil)
  my.wish = {id = "furniture", day = S.day(), n = R.count(HOMES[2])} T.emit("home_things", {home = my.k, seats = {{x = 1, y = 2, z = 3}}}) home(0) T.ok("something for the living room", my.wish == nil and T.told("We live somewhere now"), T.notices())
  my.wish = {id = "shop", day = S.day() - 5, n = 0} home(0) T.ok("forgotten: no harm done", my.wish == nil and my.wished == S.day())
  my.wish = {id = "shop", day = S.day() + 9, n = 0} home(0) T.ok("a day still to come (an older save): dropped", my.wish == nil)
  local P = T.need("P", "=resident") local with = P.risk(HOMES[2]) my.k = nil T.ok("burglars come half as often", math.abs(with * 2 - P.risk(HOMES[2])) < 0.001, with)
end)

panelCase("switched off and on again", function()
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
  mine.pegassi = true mine.harbourdock = true vh.store.set("home.owned", mine)      -- a store of today with a dock: that one of 0.13 has none
  vh.store.set("home.state", {harbourdock = {spots = {["1"] = {x = -1930.5, y = 731.5, z = 0, h = 2}}}}) vh.store.set("home.empty", {harbourdock = true})
  T.mark() T.part("home", true) fakes() quick()
  T.ok("still yours, with the safe", owned().starlet == true and T.need("safe") == kept and T.says("In the safe") == "$" .. kept, T.says("In the safe"))
  T.emit("estate_places_ask", {}) T.wait(60) local c, e = T.sent("estate_places")
  T.ok("the dock as well, with the berth you chose", owned().harbourdock == true and c >= 1 and #e.list == 1 and e.list[1].spots[1].x == -1930.5 and e.list[1].spots[1].chosen, tostring(c)) owned().harbourdock = nil
  T.ok("the penthouse is taken back", T.told("no longer for sale") and not owned().pegassi, T.notices())
  T.purse(0) T.press("Get my money back for a home no longer for sale")
  T.till(14000, function() return T.purse() >= 19500 end) T.wait(700)
  T.ok("$19,500 come back", T.purse() == 19500 and T.told("$19500 back"), "$" .. T.purse())
  T.press("Get my money back for a home no longer for sale") T.wait(200)
  T.ok("only once", T.purse() == 19500 and T.told("nothing to give back"), "$" .. T.purse())
end)

-- Which homes have a real door of the game that can be locked, and how far away it is (2026-12-25: four homes tried, none had one).
panelCase("the real doors of all homes, in the game", function()
  T.part("home", true)                            -- the case before left it off: what is read below has to be of a part that runs
  T.mark() T.emit("estate_places_ask", {}) T.wait(60) T.ok("the part runs for it", T.sent("estate_places") >= 1)
  local reach = T.need("reach", "=estate")
  local function N(name, ...) return vh.native(name, ...) end
  local me = N("PLAYER::PLAYER_PED_ID")
  if T.rehearsal or not me or not vh.has("doors_near") then return T.skip("which homes have a real door", "only in the game") end
  local from, some, tried = N(COORDS, me, true), 0, 0
  local function back() N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, from, false, false, false, 0.0) N("ENTITY::FREEZE_ENTITY_POSITION", me, false) end
  T.later(back)
  for _, h in ipairs(LIST) do
    if not h.land or h.kind == "hangar" or h.kind == "boathouse" or h.kind == "shop" then
      tried = tried + 1
      N("ENTITY::FREEZE_ENTITY_POSITION", me, true)
      N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = h.x, y = h.y, z = h.z + 1.0}, false, false, false, 0.0)
      local list, seen = {}, {-1, at = 0}
      T.wait(2000)
      T.till(3500, function()                    -- the doors come one after the other: until their number stays for a second
        list = vh.doors_near(h.x, h.y, h.z, 60) or {}
        seen = #list > 0 and #list == seen[1] and seen or {#list, at = vh.ticks()}
        return #list > 0 and vh.ticks() - seen.at > 1000
      end)
      local mine, can, first = 0, 0, nil
      for _, d in ipairs(list) do
        local close = math.abs(d.z - h.z) <= 7
        if close and d.far <= reach(h) then mine = mine + 1 if d.lockable then can = can + 1 end end
        if d.lockable and close and not first then first = d end
      end
      if can > 0 then some = some + 1 end
      T.value(h.id .. " (" .. h.kind .. ")", string.format("%d doors within 60 m, %d within its %.0f m, %d of them with a lock%s", #list, mine, reach(h), can,
        first and string.format("; the nearest with a lock %.1f %.1f %.1f, %.1f m away, %s", first.x, first.y, first.z, first.far, first.locked and "locked" or "not locked") or ""))
    end
  end
  back()
  T.value("homes with a real door that can be locked", some .. " of " .. tried)
end)

-- In the game: a real room is taken with money that is made up, entered on foot, and left again. start: you come on foot from there first.
local function motelStay(id, start)
  local tag, which = start and id or "motel", start and id .. ": " or ""
  local function N(name, ...) return vh.native(name, ...) end
  local me = N("PLAYER::PLAYER_PED_ID")
  if T.rehearsal or not me or not vh.has("doors_near") then return T.skip("a motel room", "only in the game") end
  if N("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) ~= 0 then return T.skip("a motel room", "you are in a room") end
  local M, flat, r = T.need("A", "=estate").motels, T.need("A", "=estate").flat, nil
  for _, x in ipairs(M.ROOMS) do if x.id == id then r = x end end
  local from, before = N(COORDS, me, true), T.need("my", "=motels")
  local function put(x, y, z) N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = x, y = y, z = z + 1.0}, false, false, false, 0.0) end
  local function look() M.tick() T.wait(300) end
  T.later(function()
    T.set("my", nil, "=motels") put(from.x, from.y, from.z - 1.0) M.postpone() N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
    T.set("my", before, "=motels") if before then vh.store.set("motel", before) else vh.store.delete("motel") end
  end)
  T.set("my", nil, "=motels") T.purse(1000, 5000)
  local s = start or {x = r.x - r.ix * 1.3, y = r.y - r.iy * 1.3, z = r.z}
  put(s.x, s.y, s.z) N("ENTITY::FREEZE_ENTITY_POSITION", me, true) T.wait(3000) N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
  if start then                                   -- what stands before the door: does one come round it?
    local at, from0 = {x = r.x - r.ix * 0.9, y = r.y - r.iy * 0.9, z = r.z + 1.0}, vh.ticks()
    T.wait(800) T.shot(tag .. "-from")
    local p = N(COORDS, me, true)
    T.ok(which .. "the place you come from holds you", p ~= nil and math.abs(p.z - s.z - 1.0) < 0.5, p and string.format("%.2f m over the floor, %.1f m from the door", p.z - s.z, flat(p, r)) or "no place")
    N("TASK::TASK_GO_TO_COORD_ANY_MEANS", me, at, 1.0, nil, false, 0, 0.0)
    local there = T.till(25000, function() p = N(COORDS, me, true) return p ~= nil and flat(p, at) < 0.9 and math.abs(p.z - at.z) < 0.6 end)
    N("TASK::CLEAR_PED_TASKS", me, true, false)
    T.ok(which .. "on foot you come to the door", there == true, string.format("%.1f m from it after %.0f s", p and flat(p, at) or -1, (vh.ticks() - from0) / 1000))
    T.shot(tag .. "-came")
    if not there then put(r.x - r.ix * 0.9, r.y - r.iy * 0.9, r.z) T.wait(1500) end
  end
  local function door() for _, d in ipairs(vh.doors_near(r.x, r.y, r.z, 2.0) or {}) do if d.lockable then return d end end end
  T.till(6000, function() look() return T.panel() ~= nil end)
  T.ok(which .. "the room is offered at its door", T.panel() ~= nil and T.panel().text == "Rent this room", door() and tostring(door().locked) or "no door")
  if not T.panel() then return end
  T.answer("use") T.wait(200) T.answer("cash") T.wait(300)
  T.ok(which .. "rented", M.mine() == r)
  T.till(8000, function() look() return door() and not door().locked end)
  T.ok(which .. "the door is unlocked", door() and not door().locked)
  T.shot(tag .. "-door")
  N("TASK::TASK_GO_TO_COORD_ANY_MEANS", me, {x = r.x + r.ix * 3, y = r.y + r.iy * 3, z = r.z + 1.0}, 1.0, nil, false, 0, 0.0)
  local walked = T.till(12000, function() return M.inside() ~= nil end)
  T.value(which .. "walked in through the open door", walked and "yes" or "no")
  T.shot(tag .. "-on-the-way")
  N("TASK::CLEAR_PED_TASKS", me, true, false)
  if not walked then put(r.x + r.ix * 1.8, r.y + r.iy * 1.8, r.z) T.wait(1500) end
  look() T.ok(which .. "inside: your room", M.inside() == r and T.panel() ~= nil and T.panel().text == "Your room")
  T.shot(tag .. "-inside")
  local my = T.need("my", "=motels") my.till = my.from my.from = my.from - 1440
  look() T.ok(which .. "the time is up: nobody is locked in", M.mine() == r and door() and not door().locked)
  local out = start and 1.2 or 2                 -- the lattice of the Velvet Palm begins behind that
  put(r.x - r.ix * out, r.y - r.iy * out, r.z) T.wait(1500) look()
  T.till(5000, function() return door() and door().locked end)
  T.ok(which .. "outside: the door is locked again", M.mine() == nil and door() and door().locked)
  T.shot(tag .. "-locked")
end
panelCase("a motel room, for real", function() motelStay("bigday109") end)
-- The same at the two others, from a place on the walk outside (reckoned by us from the game's collision). At the Velvet Palm a wooden lattice
-- stands before the door; the gap in it is about four metres to the side.
panelCase("two more motel rooms, for real", function()
  motelStay("velvetpalm", {x = -1130.84, y = -976.97, z = 4.30})
  motelStay("easyinn", {x = -6107.37, y = 4366.79, z = 15.30})
end)

-- The motel rooms of the game (2026-12-26, the user wants to rent them): door, way in and direction reckoned by us from the game's files. Nothing is
-- unlocked here. The last word of a line = only looked at from outside: the safehouse of the story, a door of its own kind, rooms of a mission.
panelCase("the motel rooms of the game, what is there", function()
  local ROOMS = {
    {"starlet-01", -5350.60, 3502.60, 65.80, -0.479, 0.878},
    {"starlet-02", -5357.20, 3498.90, 65.80, -0.479, 0.878},
    {"starlet-03", -5360.20, 3497.30, 65.80, -0.479, 0.878},
    {"starlet-04", -5364.90, 3494.70, 65.80, -0.479, 0.878},
    {"starlet-05", -5366.40, 3489.50, 65.80, -0.871, -0.491},
    {"starlet-06", -5362.80, 3483.00, 65.80, -0.871, -0.491, true},
    {"starlet-07", -5361.20, 3480.00, 65.80, -0.871, -0.491},
    {"starlet-08", -5357.60, 3473.50, 65.80, -0.871, -0.491},
    {"starlet-09", -5353.80, 3466.70, 65.80, -0.871, -0.491},
    {"starlet-10", -5350.20, 3460.20, 65.80, -0.871, -0.491, true},
    {"starlet-11", -5348.50, 3457.20, 65.80, -0.871, -0.491},
    {"starlet-12", -5344.90, 3450.70, 65.80, -0.871, -0.491},
    {"starlet-13", -5343.30, 3447.70, 65.80, -0.871, -0.491},
    {"starlet-14", -5339.70, 3441.20, 65.80, -0.871, -0.491},
    {"velvet-palm-1", -1132.90, -970.00, 4.30, 0.349, 0.937},
    {"sweetbay-1", -6794.20, 143.90, 14.30, 0.956, -0.292, true},
    {"sweetbay-2", -6821.60, 136.40, 11.10, -0.292, -0.956, true},
    {"sweetbay-3", -6823.80, 158.70, 14.30, -0.956, 0.292, true},
    {"big-day-1", -2787.00, 4519.90, 22.90, 0.966, -0.260},
    {"big-day-2", -2782.90, 4535.20, 22.90, 0.966, -0.260},
    {"big-day-3", -2780.90, 4542.80, 22.90, 0.966, -0.260},
    {"easy-inn-1", -6104.90, 4371.60, 15.30, 0.936, -0.352},
    {"manatee-1", -3027.90, -4114.00, 1.80, 0.419, 0.908},
    {"manatee-2", -3018.10, -4118.60, 1.80, 0.419, 0.908},
    {"sunlite-1", 1914.70, 415.60, 6.10, 0.140, 0.990},
    {"big-day-4", -2806.30, 4514.00, 22.90, -0.250, -0.968},
  }
  local function N(name, ...) return vh.native(name, ...) end
  local me = N("PLAYER::PLAYER_PED_ID")
  if T.rehearsal or not me or not vh.has("doors_near") then return T.skip("the motel rooms", "only in the game") end
  if N("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) ~= 0 then return T.skip("the motel rooms", "you are in a room") end
  local from, hour, minute, cam = N(COORDS, me, true), N("CLOCK::GET_CLOCK_HOURS"), N("CLOCK::GET_CLOCK_MINUTES"), nil
  local function noCam() if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) cam = nil end end
  T.later(function()
    noCam()
    N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, from, false, false, false, 0.0) N("ENTITY::FREEZE_ENTITY_POSITION", me, false)
    if hour then N("CLOCK::SET_CLOCK_TIME", hour, minute or 0, 0, false) end
  end)
  N("CLOCK::SET_CLOCK_TIME", 12, 0, 0, false)
  local function stand(x, y, z, fixed) N("ENTITY::FREEZE_ENTITY_POSITION", me, fixed) N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", me, {x = x, y = y, z = z + 1.0}, false, false, false, 0.0) end
  local function shot(name, a, b)
    cam = N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 65.0) N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    N("CAM::SET_CAM_COORD", cam, a, false) N("CAM::POINT_CAM_AT_COORD", cam, b)
    T.wait(400) T.shot(name) noCam()
  end
  local locks, floors = 0, 0
  for _, r in ipairs(ROOMS) do
    local id, x, y, z, ix, iy, look = table.unpack(r)
    -- a metre to the side of the camera, so that you do not stand before the number
    stand(x - ix * 2.2 - iy * 1.5, y - iy * 2.2 + ix * 1.5, z, true)
    T.wait(1500)
    local list = {}
    T.till(3000, function() list = vh.doors_near(x, y, z, 2.0) or {} return #list > 0 end)
    local d = list[1]
    if d and d.lockable then locks = locks + 1 end
    local room = N("INTERIOR::GET_INTERIOR_AT_COORDS", {x = x + ix * 2, y = y + iy * 2, z = z + 1.0}) or 0
    local ready = room ~= 0 and N("INTERIOR::IS_INTERIOR_READY", room) == true
    local places = {}
    for _, p in ipairs(vh.has("places_near") and vh.places_near(x, y, z, 5) or {}) do places[#places + 1] = string.format("%s%s%s", tostring(p.id), p.shut and " shut" or "", p.hidden and " hidden" or "") end
    shot(id .. "-door", {x = x - ix * 2.4, y = y - iy * 2.4, z = z + 1.6}, {x = x, y = y, z = z + 1.4})
    local inside = "not tried"
    if room ~= 0 and not look then
      T.till(4000, function() ready = N("INTERIOR::IS_INTERIOR_READY", room) == true return ready end)
      stand(x + ix * 1.6, y + iy * 1.6, z, true) T.wait(700)
      N("ENTITY::FREEZE_ENTITY_POSITION", me, false) T.wait(1300)
      local p = N(COORDS, me, true)
      local holds = p ~= nil and math.abs(p.z - z - 1.0) < 0.4
      if holds then floors = floors + 1 end
      inside = string.format("%.2f m over the door's floor, %s", p and p.z - z or -99, N("INTERIOR::GET_INTERIOR_FROM_ENTITY", me) == room and "in the room" or "not in the room")
      N("ENTITY::FREEZE_ENTITY_POSITION", me, true)
      shot(id .. "-inside", {x = x + ix * 0.7, y = y + iy * 0.7, z = z + 1.65}, {x = x + ix * 4, y = y + iy * 4, z = z + 0.9})
    end
    T.value(id, string.format("door %s; room %s, %s; inside: %s; places: %s", d and string.format("%.1f m away, %s, %s%s", d.far, d.lockable and "with a lock" or "without a lock", d.locked and "locked" or "not locked",
      d.fixed and ", never opened by the game" or "") or "none", room ~= 0 and "known" or "none", ready and "ready" or "not ready", inside, #places > 0 and table.concat(places, ", ") or "none"))
  end
  T.value("motel rooms with a door that has a lock", locks .. " of " .. #ROOMS)
  T.value("motel rooms whose floor holds you", tostring(floors))
end)

-- What only the game can tell (question 423): one star less by way of all of them, with the most possible held for a moment. How many come back, where the
-- police go then, and what the officer at the door looks like. You stand in the open, nothing is shot, the stars are gone at the end.
T.case("in the game: lying low", function()
  if T.rehearsal then return T.skip("lying low", "only in the game") end
  local S, P, L, N = T.need("S", "=low"), T.need("P", "=low"), T.need("L", "=low"), vh.native
  local me, place = S.me(), T.need("place", "=low")
  if not me or S.car(me) or vh.mission() ~= false then return T.skip("lying low", "you are not on foot") end
  T.keep(cfg) T.keep(S) S.engaged = function() end
  local function level() return N("PLAYER::GET_PLAYER_WANTED_LEVEL", me) end
  local function read(what) return string.format("%s: level %s, score %s, last seen %s s, %d people within 80 m", what, tostring(level()), tostring(N("LAW::GET_WANTED_SCORE", me)), tostring(N("LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW", me, 0, false)), #vh.nearby_people(80, 48)) end
  local most = N("PLAYER::GET_MAX_WANTED_LEVEL")
  T.later(function() L.stop() L.forget() N("PLAYER::SET_MAX_WANTED_LEVEL", most) N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) end)
  cfg.low = false L.stop() T.value("before", read("before"))
  -- does a smaller "most possible" alone take one away? Then nobody has to be told anew where you are
  vh.emit("police_called", {from = "home"}) N("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 2) T.till(4000, function() return level() >= 2 end) T.wait(1500) T.value("two stars", read("two"))
  N("PLAYER::SET_MAX_WANTED_LEVEL", 1) T.wait(2500) T.value("the most possible is 1: the level", tostring(level())) N("PLAYER::SET_MAX_WANTED_LEVEL", most) T.wait(1000)
  if level() < 2 then N("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", me, 2) T.wait(1500) end
  -- the way of low.lua, with the home where you stand
  local at = S.pos(me) local here = {id = "probe", name = "The probe", x = at.x, y = at.y, z = at.z}
  T.set("place", function() return {k = "probe", home = nil, name = "here", at = at, kind = "door"} end, "=low") T.later(function() T.set("place", place, "=low") end)
  T.value("level before the first one goes", tostring(level())) L.forget() cfg.low, cfg.low_time = true, 10
  T.game("lying low begins", T.till(12000, function() return L.state() ~= nil end) == true, L.text()) T.shot("the line at the top")
  local from = level() T.till(25000, function() return level() < from end) T.game("one star less", level() == from - 1, "from " .. from .. " to " .. level()) T.wait(3000) T.value("three seconds later", read("after")) T.game("it stays at that", level() == from - 1, tostring(level())) T.shot("one star less")
  T.till(25000, function() return level() == 0 end) T.game("then none", level() == 0, tostring(level())) L.stop() L.forget() cfg.low = false N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", me) T.wait(1000)
  local h = N("ENTITY::GET_ENTITY_HEADING", me)
  local q = P.stands(here, "officer", {at = {x = at.x - math.sin(h) * 4, y = at.y + math.cos(h) * 4, z = at.z}, model = "s_m_x_ca_policeambient_00", name = "Officer", pose = "arms", text = "Talk to the officer", stay = 30000, right = 0, ahead = 0})
  T.game("an officer stands at the door", q ~= nil) if q then T.later(function() S.leave(q, "probe", "now") end) T.wait(3500) T.shot("the officer at the door") T.look("somebody in uniform waits, arms crossed", "picture 'the officer at the door'") end
end)

-- What only the game can tell: every kind of the shelter once, four at a time, fifteen seconds each. Do they stand on the ground, stay alive, walk
-- where they are sent, and does a bird stay down? Then three of them live for half a minute at a home of yours that exists only for this test.
T.case("every kind of animal, at a home", function()
  if T.rehearsal then return T.skip("every kind of animal", "only in the game") end
  local S, A, N = T.need("S", "=people"), T.need("A", "=estate"), vh.native
  local G, me, cam = A.shelter, S.me(), nil
  if not me or S.car(me) or not S.free() then return T.skip("every kind of animal", "you are not on foot, or not free") end
  local from, way, put = S.pos(me), N("ENTITY::GET_ENTITY_HEADING", me), {}
  local fx, fy = -math.sin(way), math.cos(way)
  local function at(ahead, side) return {x = from.x + fx * ahead + fy * side, y = from.y + fy * ahead - fx * side, z = from.z} end
  local function noCam() if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) cam = nil end end
  local function shot(name, a, b)
    cam = N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 55.0) N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    N("CAM::SET_CAM_COORD", cam, a, false) N("CAM::POINT_CAM_AT_COORD", cam, b) T.wait(400) T.shot(name) noCam()
  end
  local function clear() for _, o in ipairs(put) do if o.q then S.leave(o.q, "probe", "now") end end put = {} end
  T.later(function() noCam() clear() end)
  -- No stars meanwhile, and whoever hunts stands with others of their size: on 2026-12-27 a parakeet and a snake beside a raccoon and an opossum were
  -- dead, there was a star, and the game put the player 383 m away. Every animal after that came where nobody was and was gone.
  local most = N("PLAYER::GET_MAX_WANTED_LEVEL")
  N("PLAYER::SET_MAX_WANTED_LEVEL", 0) T.later(function() N("PLAYER::SET_MAX_WANTED_LEVEL", most) end)
  local SORT, kinds, groups = {dog = 1, cat = 1, raccoon = 1, opossum = 1, skunk = 1, otter = 1, snake = 2, deer = 2, horse = 2, cow = 2, goat = 2, sheep = 2, pig = 2, boar = 2}, {{}, {}, {}}, {}
  for _, sp in ipairs(G.SPECIES) do local list = kinds[SORT[sp.id] or 3] list[#list + 1] = sp end
  for _, list in ipairs(kinds) do for first = 1, #list, 4 do groups[#groups + 1] = {table.unpack(list, first, math.min(first + 3, #list))} end end
  local good, all, seen = 0, #G.SPECIES, 0
  for _, group in ipairs(groups) do
    if not S.alive(me) or S.far(S.pos(me), from) > 50 then T.skip("the other animals", "you are no longer at the place: " .. seen .. " of " .. all .. " looked at") break end
    seen = seen + #group
    local names = {}
    for i = 0, 3 do
      local sp = group[i + 1]
      if sp then
        local q, why = S.person{model = sp.looks[1][2], at = at(6, i * 2.6 - 3.9), heading = way % (2 * math.pi), guest = true}
        if q then N("ENTITY::SET_ENTITY_INVINCIBLE", q.ped, true) end
        put[#put + 1] = {sp = sp, q = q, why = why} names[#names + 1] = sp.id
        T.wait(250)
      end
    end
    local function up(o) return S.there(o.q.ped) and N("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", o.q.ped, false) or -99 end
    T.wait(3000)
    for i, o in ipairs(put) do if o.q and S.there(o.q.ped) then
      o.p, o.up, o.top = S.pos(o.q.ped), up(o), up(o)
      o.goal = at(11, (i - 1) * 2.6 - 3.9)
      N("TASK::TASK_GO_TO_COORD_ANY_MEANS", o.q.ped, o.goal, 1.0, nil, false, 0, -1.0)
    end end
    shot(table.concat(names, "-") .. " after 3 s", at(0.5, 0), at(6, 0))
    for _ = 1, 11 do T.wait(1000) for _, o in ipairs(put) do if o.p and S.there(o.q.ped) then o.top = math.max(o.top, up(o)) end end end
    for _, o in ipairs(put) do
      if not o.p then T.game(o.sp.id .. " comes", false, tostring(o.why or "it was gone after 3 s"))
      else
        local lives = S.alive(o.q.ped)
        local p = S.there(o.q.ped) and S.pos(o.q.ped) or o.p
        local ok = lives and S.far(p, from) < 30 and o.top < 2.5
        if ok then good = good + 1 end
        T.value(o.sp.id, string.format("3 s: %.2f m over the ground; 15 s: %s, walked %.1f m, %.1f m from its goal, %.1f m from you, %.2f m over the ground, at most %.2f", o.up, lives and "alive" or "not alive", S.far(p, o.p), S.far(p, o.goal), S.far(p, from), up(o), o.top))
        T.game(o.sp.id .. " stays, alive and on the ground", ok)
        T.game(o.sp.id .. " walks where it is sent", lives and S.far(p, o.p) > ((o.sp.id == "turtle" or o.sp.id == "tortoise") and 0.3 or 1.5), string.format("%.1f m", S.far(p, o.p)))
      end
    end
    shot(table.concat(names, "-") .. " after 15 s", at(4, 0), at(11, 0))
    clear() T.wait(300)
  end
  T.value("kinds that stay", good .. " of " .. all)
  -- the real thing: a home where you stand, a rabbit, a dog and a hen, their places, the call
  local spots = T.need("spots") local h = {name = "The probe", x = from.x, y = from.y, z = from.z} local k = A.H.keyOf(h)
  if #A.H.all() > 0 and A.byKey(k) then return T.skip("three at a home", "a home of yours is right here") end
  T.keep(cfg) cfg.animals, cfg.animals_in = true, 3
  spots[#spots + 1] = h
  T.later(function() G.sendAll("probe") for i = #spots, 1, -1 do if spots[i] == h then table.remove(spots, i) end end A.keep.forget(k) end)
  local s = A.keep.of(k) s.petsAt = {pet = at(5, 0)} s.pets = {}
  for i, sp in ipairs({"rabbit", "dog", "raccoon"}) do s.pets[i] = {id = i, sp = sp, look = 1, name = sp, trait = "curious", fed = S.minute()} end
  local function there() local c = 0 for _, l in pairs(G.live()) do if l.q and l.k == k and S.alive(l.q.ped) then c = c + 1 end end return c end
  T.game("three animals come to the home", T.till(12000, function() return there() == 3 end) == true, there() .. " of 3") T.wait(12000) T.shot("they live there")
  T.game("and are still there after a while", there() == 3, there() .. " of 3") G.call() T.wait(9000)
  for _, l in pairs(G.live()) do if l.q and l.k == k then T.value(l.a.sp .. " called", string.format("%.1f m from you, %s", S.far(S.pos(l.q.ped), S.pos(me)), l.state)) end end T.shot("called")
  T.look("animals at a home", "the pictures: do they stand on the ground, and do they move as such animals do")
end)

-- What only the game can tell: both of them, ten seconds each, a body of ours in front of the camera. The two of the story are not touched, and nothing is kept.
T.case("the other one at home, for real", function()
  if T.rehearsal then return T.skip("the other one at home", "only in the game") end
  local S, R, P, N = T.need("S", "=resident"), T.need("R", "=resident"), T.need("P", "=resident"), vh.native
  local me = S.me() if not me or S.car(me) or vh.mission() ~= false then return T.skip("the other one at home", "you are not on foot, or in a mission") end
  if T.need("alone", "=resident") or N("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS") ~= false then return T.skip("the other one at home", "not now") end
  local real = N("PLAYER::VI_GET_SECONDARY_PLAYER_PED") local was = real and real ~= 0 and S.there(real) and S.pos(real) or nil T.value("the real one", was and string.format("%.0f m away", S.far(was, S.pos(me))) or "not in the world")
  if was and S.far(was, S.pos(me)) < 120 then return T.skip("the other one at home", "the real one is near") end
  for _, who in ipairs({"lucia", "jason"}) do
    local key = S.model(T.need("MODEL", "=resident")[who]) T.game(who .. ": the game knows the look", key ~= nil)
    if key then
      local yaw = math.rad((N("CAM::GET_GAMEPLAY_CAM_ROT", 2) or {z = 0}).z) local at = S.pos(me) local spot = {x = at.x - math.sin(yaw) * 2.6, y = at.y + math.cos(yaw) * 2.6, z = at.z + 0.3}
      local ped = vh.spawn_ped(key, spot, yaw + math.pi) T.game(who .. ": a body", ped ~= nil)
      if ped then
        T.later(function() if S.there(ped) then vh.delete(ped) end end)
        N("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", ped, true, true) N("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true) R.harmless(ped) N("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", ped, true)
        T.wait(2000) local o = vh.has("outfit") and vh.outfit(ped) local p, head = S.pos(ped), P.head and P.head(ped)
        T.value(who .. ": pieces of clothing", o and (type(o.pieces) == "table" and #o.pieces or o.pieces) or "not read") T.value(who .. ": place", string.format("%.1f m away, %.2f m over you, head %s", S.far(p, S.pos(me)), p.z - S.pos(me).z, type(head) == "table" and head.z and string.format("%.2f m over the middle", head.z - p.z) or "not read"))
        T.value(who .. ": in view", tostring(N("ENTITY::IS_ENTITY_ON_SCREEN", ped))) T.shot("resident-" .. who .. "-1") S.pose(ped, "drink") T.wait(4000) T.value(who .. ": drinks", tostring(S.runs(ped, "drink"))) T.shot("resident-" .. who .. "-2") T.wait(4000)
        T.game(who .. ": still there, nothing in the hand", S.there(ped) and N("WEAPON::IS_PED_ARMED", ped, 7) ~= true) T.value(who .. ": you are still yourself", tostring(S.me() == me)) local now = N("PLAYER::VI_GET_SECONDARY_PLAYER_PED") T.value(who .. ": the real one is the same", tostring(now == real)) T.game(who .. ": the real one is not this body", now ~= ped)
        vh.delete(ped) T.wait(600) T.game(who .. ": gone again", not S.there(ped)) T.look("one body of " .. who .. " in front of the camera: dressed, with the right head and hair, standing on the ground")
      end
    end
  end
end)
-- Cases of rooms_test.lua, named here because the menu looks for their names in this file:
--   T.case("homes with rooms: ...")
--   T.case("homes with rooms, for real: tour 1 to 5, the guarded ones")
--   T.case("homes with rooms, for real: tour 1")
--   T.case("homes with rooms, for real: tour 2")
--   T.case("homes with rooms, for real: tour 3")
--   T.case("homes with rooms, for real: tour 4")
--   T.case("homes with rooms, for real: tour 5")
--   T.case("homes with rooms, for real: tour 6")
--   T.case("homes with rooms, for real: the guarded ones")
--   T.case("homes with rooms, for real: bought, walked into, slept in")
-- Cases of decor_test.lua, named here for the same reason:
--   T.case("furniture: the list")
--   T.case("furniture: where a thing stands")
--   T.case("furniture: walls, ceilings and neighbours")
--   T.case("furniture: back and again")
--   T.case("furniture: the bill")
--   T.case("furniture: as it was before")
--   T.case("furniture: a bill that is paid meanwhile")
--   T.case("furniture: taken back by an older save")
--   T.case("furniture: out of an old or broken store")
--   T.case("furniture: it stands when you come")
--   T.case("furniture: without spawning")
--   T.case("furniture: a menu that need not wait for the game")
--   T.case("furniture: a death or another character beside the home")
--   T.case("furniture: homes with rooms")
--   T.case("furniture: layouts and files")
--   T.case("furniture: only trying it")
--   T.case("furnishing: place, turn, take back")
--   T.case("furnishing: what does not go")
--   T.case("furnishing: what ends it")
--   T.case("furnishing: the list to choose from")
--   T.case("furniture: the home is sold")
--   T.case("furniture: its pages")
--   T.case("in the game: furniture of your own")
--   T.case("in the game: sixty things in rows")
