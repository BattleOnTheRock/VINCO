-- Test of Small businesses (docs/mod-tests.md): opening, an hour of the clock for each kind, goods, the till, the manager, robbers
-- and the way there and back. Where you stand, the clock, the rain and the luck are stand-ins.
local KINDS, cfg = T.need("KINDS"), T.need("cfg")
local HOME = {x = 20000.0, y = 20000.0, z = 5.0}
local w = {}                                                 -- at, minute, rain, wanted, mission, car, ms, exists, dead
local names = {}

local function shops() return T.need("shops") end
local function shop(i) return shops()[i or 1] end
local function tick(ms) T.set("nextTick", 0) T.wait(ms or 150) end                        -- the mod looks once a second: at once
local function hour(n) for _ = 1, n or 1 do w.minute = w.minute + 60 tick() end end       -- the clock goes on, hour by hour
local function luck(v, percent)                              -- math.random(): v, math.random(100): percent, anything else its lowest
  local was = math.random
  math.random = function(a, b) if not a then return v elseif a == 100 and not b then return percent or 50 end return b and a or 1 end
  T.later(function() math.random = was end)
end
local function start()                                       -- no business yet, ten in the morning, average luck: an hour brings what its kind says
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  w = {at = {x = HOME.x, y = HOME.y, z = HOME.z}, minute = 600, rain = 0, wanted = 0, ms = 0, exists = true}
  names = {}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return w.at end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.minute // 60 % 24 end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", function() return w.minute % 60 end)
  T.fake("MISC::GET_RAIN_LEVEL", function() return w.rain end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end)
  T.fake("PED::IS_PED_ON_FOOT", function() return not w.car end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car and ped or nil end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.ms end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function() return w.exists end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return w.dead or false end)
  T.fakeVh("mission", function() return w.mission or false end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = p.z}, 0 end)
  T.fakeVh("ask_text", function(_, first, fn) fn(names[1] and table.remove(names, 1) or first) end)
  T.keep(T.need("stats"))
  local function empty()
    T.need("endHeist")() T.need("endRun")()
    for i = #shops(), 1, -1 do table.remove(shops(), i) end
    T.set("pick", 1) T.set("rest", 0) T.set("lastMinute", nil) T.set("repAt", -99999) T.set("dealersAt", -99999) T.set("today", 0) T.set("reported", 0)
    T.set("econAt", -1e9, "=more") T.set("econAt", -1e9, "=stage") T.set("deal", nil, "=purse") T.need("_ENV").vh.store.set("deal", nil)
    T.need("placeMarks")() T.need("build")()
  end
  empty()
  T.later(empty)
  T.toggle("Something happens each day", false) T.toggle("People in the shop", false)      -- these have cases of their own
  luck(.5)
  T.purse(100000)
end
local function open(kind, x)                                 -- opens one x metres to the east and goes there
  w.at = {x = HOME.x + (x or 0), y = HOME.y, z = HOME.z}
  T.choose("Kind", kind)
  T.press("Open it where I stand") tick()
  return shop(#shops())
end

T.case("the five kinds: price, hours, goods", function()
  start()
  local want = {{"Food stand", 2500, "$264", "09:00 to 21:00", "$180 for 36 hours"}, {"Kiosk", 5000, "$578", "06:00 to 23:00", "$420 for 50 hours"}, {"Car wash", 9000, "$720", "08:00 to 20:00", "$700 for 60 hours"},
                {"Bar", 14000, "$1050", "18:00 to 04:00", "$1100 for 40 hours"}, {"Night club", 20000, "$1360", "21:00 to 05:00", "$1500 for 32 hours"}}
  for i, k in ipairs(want) do
    T.need("endRun")() while #shops() > 0 do table.remove(shops()) end
    T.purse(100000) T.mark()
    local s = open(i)
    T.ok(k[1] .. ": what the page promises", T.says("Income a day, about") == k[3] and T.says("Opening hours") == k[4] and T.says("Full shelves") == k[5], T.says("Income a day, about") .. " a day, " .. T.says("Opening hours") .. ", " .. T.says("Full shelves"))
    T.ok(k[1] .. " costs $" .. k[2], T.purse() == 100000 - k[2] and s ~= nil and s.name == k[1] and s.stock == .5 and T.told("half a stock is in"), "paid $" .. 100000 - T.purse())
    local sum, hours, used = 0, 0, 0                                  -- a whole day: every open hour brings its share, a closed one nothing
    for h = 0, 23 do
      s.till, s.stock = 0, 1
      T.need("anHour")(h)
      sum = sum + s.till
      if s.till > 0 then hours = hours + 1 end
      used = used + 1 - s.stock
    end
    T.near(k[1] .. ": goods used in a day", used, hours / tonumber(k[5]:match("for (%d+)")), .001)
    T.ok(k[1] .. ": a whole day brings it", "$" .. sum == k[3], "$" .. sum .. " in " .. hours .. " open hours")
  end
end)

T.case("where and when you can open one", function()
  start()
  local function no(what, text) T.mark() T.press("Open it where I stand") T.ok("not " .. what, #shops() < 3 and T.told(text) or #shops() == 3 and T.told(text), T.notices()) end
  T.choose("Kind", 1)
  w.car = true no("from the car", "get out of the car first")
  w.car, w.wanted = nil, 1 no("while wanted", "not now")
  w.wanted, w.mission = 0, true no("in a mission", "not now")
  w.mission = nil T.purse(2499) no("without the money", "not opened")
  T.ok("and nothing was paid", #shops() == 0 and T.purse() == 2499, "$" .. T.purse())
  T.purse(100000) open(1)
  w.at.x = HOME.x + 50 no("50 m from the last one", "is too close")
  open(1, 70) open(2, 140)
  T.ok("a second food stand has a name of its own", shop(2).name == "Food stand 2", shop(2).name)
  w.at.x = HOME.x + 300 no("a fourth", "three are the most")
  T.ok("three on the map", #shops() == 3 and #T.need("marks") == 3, #T.need("marks") .. " markers")
  T.toggle("Show them on the map", false)
  T.ok("the markers can go", #T.need("marks") == 0, #T.need("marks") .. " markers")
end)

T.case("the clock earns", function()
  start()
  local s = open(1)
  tick() hour(3)                                             -- 10:00 to 13:00
  T.ok("three hours of the clock", s.till == 66 and T.says("Food stand"):find("open, goods 42 %, till $66 of $900", 1, true) == 1, T.says("Food stand"))
  w.minute = w.minute + 5 * 60 tick()
  T.ok("five hours at once, as in a sleep, count too", s.till == 66 + 5 * 22, "$" .. s.till)
  w.minute = w.minute - 5 tick()
  T.ok("set back by five minutes: nothing", s.till == 176, "$" .. s.till)
  s.till = 0 hour(4)                                         -- 18:00 to 22:00: three open hours
  T.ok("from 21:00 it is closed", s.till == 66 and T.says("Food stand"):find("closed", 1, true) == 1, "$" .. s.till .. "; " .. T.says("Food stand"))
  w.minute = 600 T.set("lastMinute", nil) tick()
  s.till, s.stock = 0, 1 / 36 T.mark() hour(1)
  T.ok("the last goods are sold", s.stock < .001 and s.till == 22 and T.told("run out of goods"), T.notices())
  hour(2)
  T.ok("no goods, no income", s.till == 22, "$" .. s.till)
  s.stock, s.till = 1, 890 T.mark() hour(1)
  T.ok("a full till", s.till == 900 and T.told("the till of Food stand is full"), "$" .. s.till)
  T.mark() hour(1)
  T.ok("holds no more and says it once", s.till == 900 and T.notices() == "", "$" .. s.till .. T.notices())
end)

T.case("what changes the income", function()
  start()
  local s = open(1)
  local anHour = T.need("anHour")
  local function earns(set) set() s.till, s.stock = 0, 1 anHour(12) return s.till end
  T.ok("average luck: $22", earns(function() end) == 22, "$" .. s.till)
  T.slide("Income", 300) T.ok("income 300 %", earns(function() end) == 66, "$" .. s.till)
  T.slide("Income", 100)
  T.emit("reputation", {value = 100}) T.wait(100) T.near("the best name: a third more", earns(function() end), 22 * 4 / 3, 1)
  T.emit("reputation", {value = 0}) T.wait(100) T.near("the worst: a third less", earns(function() end), 22 * 2 / 3, 1)
  T.emit("reputation", {value = 50}) T.wait(100) T.ok("a middling one: as always", earns(function() end) == 22, "$" .. s.till)
  w.rain = 1 T.ok("a stand in the rain sells less", earns(function() end) < 22 and T.says("Food stand"):find("quiet: it rains", 1, true) ~= nil, "$" .. s.till .. "; " .. T.says("Food stand"))
  T.need("stats") while #shops() > 0 do table.remove(shops()) end
  s = open(3) local rain = earns(function() end) w.rain = 0
  T.ok("nobody washes a car in the rain", rain < earns(function() end) / 4, "$" .. rain .. " instead of $" .. s.till)
  while #shops() > 0 do table.remove(shops()) end
  s = open(4) local dry = (function() s.till, s.stock = 0, 1 anHour(20) return s.till end)()
  w.rain = 1 s.till = 0 anHour(20)
  T.ok("a bar fills up in the rain", s.till > dry, "$" .. s.till .. " instead of $" .. dry)
end)

T.case("collecting the till", function()
  start()
  local s = open(5)
  T.purse(0) T.mark() T.press("Collect the till here")
  T.ok("an empty till", T.told("is empty") and T.purse() == 0, T.notices())
  s.till = 5600 T.key("Collect the till here")
  T.ok("$5,000 at a time", T.purse() == 5000 and s.till == 600 and T.says("Earned in all") == "$" .. T.need("stats").earned, "$" .. T.purse() .. ", till $" .. s.till)
  T.press("Collect the till here")
  T.ok("the rest", T.purse() == 5600 and s.till == 0, "$" .. T.purse())
  s.till, w.at.x = 100, HOME.x + 30 T.mark() T.press("Collect the till here")
  T.ok("only on the spot", T.told("stand at one of your businesses") and T.purse() == 5600, T.notices())
end)

T.case("ordering goods", function()
  start()
  local s = open(1)
  T.purse(1000) T.mark() T.press("Order goods")
  T.ok("half the shelves are missing: $90", T.purse() == 910 and T.says("Food stand"):find("(coming)", 1, true) ~= nil, "paid $" .. 1000 - T.purse())
  T.mark() T.press("Order goods")
  T.ok("not twice", T.told("on their way") and T.purse() == 910, T.notices())
  tick() hour(2)
  T.ok("two hours later not yet", s.order == 1 and s.stock < .5, "goods " .. s.stock)
  T.mark() hour(1)
  T.ok("three hours later they are there", s.order == nil and s.stock > .95 and T.told("are there"), T.notices())
  s.stock = 1 T.mark() T.press("Order goods")
  T.ok("full shelves need nothing", T.told("shelves are full") and T.purse() == 910, T.notices())
  s.stock = 0 T.purse(179) T.mark() T.press("Order goods")
  T.ok("no money, no goods", T.told("not ordered") and s.order == nil and T.purse() == 179, T.notices())
end)

T.case("a manager", function()
  start()
  local s = open(1)
  T.purse(5000) T.press("Hire a manager ($2500)")
  T.ok("costs $2,500", T.purse() == 2500 and s.manager == true, "paid $" .. 5000 - T.purse())
  T.mark() T.press("Hire a manager ($2500)")
  T.ok("one is enough", T.told("has that already") and T.purse() == 2500, T.notices())
  local anHour = T.need("anHour")
  local clerk = T.need("_ENV").vh                            -- as the game does it: after a booking it refuses the next one for a while
  local add, take, busy = clerk.cash_add, clerk.cash_take, 0
  local function one(fn) return function(sum) if vh.ticks() < busy then return false, "the last booking is still being processed" end local ok, why = fn(sum) if ok then busy = vh.ticks() + 1500 end return ok, why end end
  T.fakeVh("cash_add", one(add)) T.fakeVh("cash_take", one(take))
  local function morning() anHour(8) for _ = 1, 9 do T.set("nextTick", 0) T.wait(600) end end
  T.purse(1000) s.till, s.stock = 800, 1
  anHour(7) tick() T.ok("not at seven", T.purse() == 1000, "$" .. T.purse())
  T.mark() morning()
  T.ok("at eight he brings 85 %", T.purse() == 1680 and s.till == 0 and T.told("manager brings you $680"), "$" .. T.purse() - 1000)
  s.till, s.stock = 0, .2 T.purse(1000) morning()
  T.ok("he orders goods when they run low, also with an empty till: $144", s.order == 3 and T.purse() == 1000 - 144, "paid $" .. 1000 - T.purse())
  s.order, s.till, s.stock = nil, 800, .2 T.purse(1000) morning()
  T.ok("till and goods on the same morning", s.order == 3 and s.till == 0 and T.purse() == 1680 - 144, "$" .. T.purse())
  s.order = nil T.purse(100000) local other = open(1, 70) other.manager, other.stock = true, 1
  s.till, s.stock, other.till = 800, 1, 400 T.purse(0) morning()
  T.ok("two managers on the same morning", T.purse() == 680 + 340 and s.till == 0 and other.till == 0, "$" .. T.purse())
  while #shops() > 0 do table.remove(shops()) end
  T.purse(100000) s = open(5) s.manager, s.level, s.stock = true, 2, 1
  T.purse(0) s.till = 10800 morning()
  T.near("a very full till: he keeps only his 15 %", T.purse(), 10800 * .85, 2)
end)

T.case("robbers", function()
  start()
  local s = open(1)
  T.slide("Robberies, chance a day", 10) T.slide("Time to get there", 180)
  local robbers = T.need("robbers")
  local function comes(v, h) luck(v) s.till = 900 robbers(h or 12) local yes = T.need("heist") ~= nil T.need("endHeist")() return yes end
  T.ok("a full till, 10 % a day", comes(.0040) and not comes(.0044), "an hour at noon: 0.42 %")
  T.ok("more at night", comes(.0060, 23) and not comes(.0065, 23), "an hour at 23:00: 0.63 %")
  T.slide("Robberies, chance a day", 0) T.ok("0 %: never", not comes(0), "chance 0")
  T.slide("Robberies, chance a day", 40)
  w.wanted = 1 T.ok("never while you are wanted", not comes(0), "wanted") w.wanted = 0
  w.mission = true T.ok("never in a mission", not comes(0), "mission") w.mission = nil
  luck(0) s.till = 900 s.stock = 1 tick() w.minute = w.minute + 180 tick()
  T.ok("never while you sleep", T.need("heist") == nil, "three hours at once")
  T.purse(2000) T.press("Put up a camera ($1200)")
  T.slide("Robberies, chance a day", 10)
  T.ok("a camera for $1,200: less than half as likely", T.purse() == 800 and comes(.0016) and not comes(.0018), "an hour at noon: 0.17 %")
  s.camera = nil
  -- in time
  w.at.x = HOME.x + 400 s.till = 800 luck(0) T.slide("Robberies, chance a day", 40)
  T.mark() hour(1)
  local _, to = T.sent("guide_to")
  T.ok("an hour of the clock brings them: you hear it and get the way", T.need("heist") ~= nil and T.told("is being robbed! Be there in 180 seconds") and type(to) == "table" and to.name == "Food stand", T.notices())
  T.mark() T.press("Sell it")
  T.ok("you can't sell it now", T.told("not while it is being robbed") and #shops() == 1, T.notices())
  T.set("nextTell", 0) T.mark() tick()
  T.ok("other events wait meanwhile", T.sent("event_running") == 1, T.sent("event_running") .. " times")
  local saved, lost, till = T.need("stats").saved, T.need("stats").robbed, s.till
  T.mark() w.at.x = HOME.x + 10 tick()
  local _, d = T.sent("deed")
  T.ok("there in time: nothing is gone, a good deed", T.need("heist") == nil and s.till == till and T.need("stats").saved == saved + 1 and type(d) == "table" and d.points > 0 and T.sent("guide_off") == 1, T.notices())
  -- too late
  w.at.x = HOME.x + 400 s.till, s.stock = 800, 0 hour(1)
  T.need("heist").till = vh.ticks() T.mark() tick()
  T.ok("too late: at least half of the till is gone", s.till <= 400 and s.till >= 80 and T.need("stats").robbed == lost + 1 and T.told("are gone from the till"), "$" .. s.till .. " left of $800; " .. T.notices())
  T.ok("the page counts them", T.says("Robberies stopped / lost") == saved + 1 .. " / " .. lost + 1, T.says("Robberies stopped / lost"))
end)

T.case("fetching the goods yourself", function()
  start()
  local s = open(1)
  local function no(what, text) T.mark() T.press("Fetch the goods myself, half price") T.ok("not " .. what, T.need("run") == nil and T.told(text), T.notices()) end
  s.stock = 1 no("with full shelves", "shelves are full")
  s.stock, s.order = 0, 2 no("when they are ordered", "on their way already")
  s.order, w.wanted = nil, 1 no("while wanted", "not now") w.wanted = 0
  T.set("nextFind", 0) T.mark() tick()
  local n, ask = T.sent("place_find")
  T.ok("it asks Map markers for shops", n == 1 and ask["for"] == "business", n .. " times")
  T.emit("place_found", {["for"] = "business", list = {{name = "Test market", x = HOME.x + 500, y = HOME.y}, {name = "Next door", x = HOME.x + 100, y = HOME.y}}}) T.wait(100)
  T.mark() T.press("Fetch the goods myself, half price") T.wait(100)
  local _, to = T.sent("guide_to")
  T.ok("a real shop, not next door", type(to) == "table" and to.name == "Test market" and T.told("you have 15 minutes"), T.notices())
  T.ok("the page shows it", T.says("Food stand"):find("(you)", 1, true) ~= nil, T.says("Food stand"))
  T.mark() T.press("Fetch the goods myself, half price") T.press("Order goods")
  T.ok("one way at a time", T.told("fetching goods already") and T.told("fetching them yourself"), T.notices())
  T.purse(1000)
  w.at.x = HOME.x + 500 T.mark() tick()
  T.ok("on foot they load nothing", T.told("come with one") and T.purse() == 1000, T.notices())
  w.car, w.ms = true, 8 tick()
  T.ok("nor into a moving car", T.need("run").state == "there" and T.purse() == 1000, T.need("run").state)
  w.at.x = HOME.x + 530 tick() w.at.x = HOME.x + 500
  w.ms, w.wanted = 0, 1 T.mark() tick()
  T.ok("nor with the police behind you", T.told("police behind you") and T.purse() == 1000, T.notices())
  w.wanted = 0 T.mark() tick()
  T.ok("loaded for half the price: $90", T.need("run").state == "back" and T.purse() == 910 and T.told("loaded, $90"), "paid $" .. 1000 - T.purse())
  w.at.x, w.car = HOME.x, nil tick()
  T.ok("without the car the goods are not here", T.need("run") ~= nil and s.stock == 0, "goods " .. s.stock)
  w.car = true T.mark() tick()
  T.ok("back with the car: full shelves", T.need("run") == nil and s.stock == 1 and T.told("are full again") and T.sent("guide_off") == 1, T.notices())
  -- what can go wrong
  local function go(back) s.stock, w.car, w.ms, w.exists = 0, true, 0, true w.at.x = HOME.x T.need("endRun")() T.purse(1000) T.press("Fetch the goods myself, half price") if back then w.at.x = T.need("run").x tick() end T.mark() end
  go() T.need("run").till = vh.ticks() - 1 tick()
  T.ok("too late: the dealer has gone", T.need("run") == nil and T.told("dealer has gone"), T.notices())
  go(true) T.need("run").till = vh.ticks() - 1 tick()
  T.ok("too late: the goods are spoiled", T.need("run") == nil and T.told("spoiled") and s.stock == 0, T.notices())
  go(true) w.exists = false tick()
  T.ok("the car is gone", T.need("run") == nil and T.told("the car is gone"), T.notices())
  w.exists = true go() T.purse(10) w.at.x = T.need("run").x tick()
  T.ok("no money at the dealer", T.need("run") == nil and T.told("not bought") and T.purse() == 10, T.notices())
  go() w.dead = true tick() w.dead = nil
  T.ok("you died: the trip is off", T.need("run") == nil and T.told("the trip is off"), T.notices())
  go() T.press("Stop fetching")
  T.ok("the button ends it", T.need("run") == nil and T.told("the trip is off"), T.notices())
  T.set("dealersAt", -99999) go()
  T.ok("without Map markers: somewhere 400 to 800 m away", T.need("run") ~= nil and math.abs(T.need("run").x - HOME.x) > 390 and math.abs(T.need("run").x - HOME.x) < 810, T.notices())
end)

T.case("making it bigger, and selling", function()
  start()
  local s = open(1)
  T.ok("the price of the first step", T.says("To make it bigger") == "$1500", T.says("To make it bigger"))
  T.purse(10000) T.press("Make it bigger")
  s.till, s.stock = 0, 1 T.need("anHour")(12)
  T.ok("40 % more income, a till for $1,260", T.purse() == 8500 and s.till == 31 and T.says("Food stand"):find("of $1260", 1, true) ~= nil, "$" .. s.till .. " an hour; " .. T.says("Food stand"))
  s.stock = 0 T.purse(1000) T.press("Order goods") s.order = nil
  T.ok("a quarter more goods to pay", T.purse() == 1000 - 225, "paid $" .. 1000 - T.purse())
  T.ok("the price of the second", T.says("To make it bigger") == "$3000", T.says("To make it bigger"))
  T.purse(3000) T.press("Make it bigger")
  T.ok("paid", T.purse() == 0 and s.level == 2, "level " .. tostring(s.level))
  T.purse(9000) T.mark() T.press("Make it bigger")
  T.ok("twice at most", T.purse() == 9000 and T.told("as big as it gets") and T.says("To make it bigger") == "as big as it gets", T.notices())
  s.till = 100 T.purse(0) T.press("Sell it")
  T.ok("half of the $7,000 you put in, and the till", T.purse() == 3600 and #shops() == 0, "$" .. T.purse())
  T.purse(100000) open(1) T.purse(0) T.press("Sell it")
  T.ok("a new one: half its price", T.purse() == 1250 and #T.need("marks") == 0, "$" .. T.purse())
  T.purse(100000) s = open(5) s.till = 3000 T.purse(0) T.press("Sell it")
  T.ok("at most $5,000", T.purse() == 5000, "$" .. T.purse())
end)

T.case("name, way and what the others hear", function()
  start()
  T.mark() T.emit("day_ask", {peek = true}) T.emit("places_ask", {}) T.wait(200)
  T.ok("without a business there is nothing to say", T.sent("day_line") == 0 and T.sent("places") == 0, T.effects())
  local a, b = open(1), open(2, 100)
  T.choose("Business", 1)
  names = {"Rosa's corner with a name that is far too long"}
  T.press("Give it a name")
  T.ok("a new name, 24 letters", a.name == "Rosa's corner with a nam" and T.says(a.name) ~= nil, a.name)
  T.mark() T.press("Lead me there") T.wait(100)
  local _, to = T.sent("guide_to")
  T.ok("the way there", type(to) == "table" and to.x == a.x and to.name == a.name, T.effects())
  a.till, b.till, b.stock = 120, 30, .1
  T.mark() T.emit("places_ask", {}) T.emit("day_ask", {peek = true}) T.wait(200)
  local _, p = T.sent("places")
  local _, d = T.sent("day_line")
  T.ok("Map markers: both with their tills", type(p) == "table" and #p.list == 2 and p.list[1].name == a.name .. ", $120", type(p) == "table" and p.list[1].name or "nothing")
  T.ok("the overview", type(d) == "table" and d.text == "$150 to collect, 1 need goods", type(d) == "table" and d.text or "nothing")
  T.set("today", 500) T.set("reported", 180) T.mark() T.emit("day_ask", {}) T.wait(200)
  _, d = T.sent("day_line")
  T.ok("the morning report", type(d) == "table" and d.text == "$320 made, $150 in the tills, 1 need goods", type(d) == "table" and d.text or "nothing")
end)

T.case("on the phone", function()
  start()
  local function ask() T.mark() T.emit("contacts_ask", {}) T.wait(200) local n, c = T.sent("contacts") return n == 1 and c.list or {} end
  local function call(name, act) T.mark() T.emit("contact_call", {from = "business", id = name, act = act}) T.wait(200) end
  T.ok("no business, no number", #ask() == 0, #ask() .. " numbers")
  local a, b = open(1), open(2, 100) a.till, b.stock = 120, .5
  local list = ask() T.ok("both, with till and shelves", #list == 2 and list[1].name == "Food stand" and list[1].sub == "$120 in the till, shelves 50 % full" and list[2].acts[1].confirm == "Order goods for $210?", list[1] and list[1].sub or "none")
  T.choose("Business", 1) T.purse(1000) call("Kiosk", "order") T.ok("ordered by phone: $210", T.purse() == 790 and b.order == 3 and not a.order, "paid $" .. 1000 - T.purse())
  T.ok("they are on their way", ask()[2].acts[1].why == "They are on their way", tostring(ask()[2].acts[1].why)) call("Kiosk", "order") T.ok("not twice", T.purse() == 790, "$" .. T.purse())
  a.stock = 1 T.ok("full shelves", ask()[1].acts[1].why == "The shelves are full", tostring(ask()[1].acts[1].why))
  call("Kiosk", "way") local _, to = T.sent("guide_to") T.ok("the way there", type(to) == "table" and to.name == "Kiosk" and to.x == b.x, T.effects())
  call("Somebody", "order") T.ok("a number that is gone", T.purse() == 790, "$" .. T.purse())
  T.ok("the menu still means the one it shows", shops()[T.need("pick")].name == T.row("Business", "choice").options[T.row("Business", "choice").value], "it shows " .. T.row("Business", "choice").options[T.row("Business", "choice").value] .. ", it means " .. shops()[T.need("pick")].name)
  T.purse(0) T.press("Sell it") T.ok("Sell it sells that one", #shops() == 1 and shop(1).name == "Kiosk", "left: " .. shop(1).name)
end)

T.case("roads of the real game", function()
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local road = vh.road_near({x = at.x + 500.0, y = at.y, z = at.z})
  T.value("a road 500 m from here", type(road) == "table" and string.format("%.0f m beside it", math.sqrt((road.x - at.x - 500) ^ 2 + (road.y - at.y) ^ 2)) or "none")
  local found                                     -- as the trip itself looks for one: the game knows the roads near you only
  for i = 0, 15 do
    local a = i * math.pi / 8
    local spot = vh.road_near({x = at.x + math.cos(a) * 300, y = at.y + math.sin(a) * 300, z = at.z})
    if type(spot) == "table" and spot.x and math.sqrt((spot.x - at.x) ^ 2 + (spot.y - at.y) ^ 2) > 200 then found = spot break end
  end
  T.game("a dealer finds a road 200 to 400 m from here", found ~= nil, found and string.format("%.0f, %.0f", found.x, found.y) or "none")
end)

-- ---------------------------------------------------------------- what came with 0.3 (more.lua, purse.lua)
local function more() return T.need("M") end
local function contact(name) T.mark() T.emit("contacts_ask", {}) T.wait(120) local _, c = T.sent("contacts") for _, x in ipairs(c and c.list or {}) do if x.name == name then return x end end end

T.case("prices, goods and the name of a shop", function()
  start()
  local s, M = open(1), more()
  local function near(what, want, set) for k, v in pairs({price = 2, grade = 2, good = 50, place = 50}) do s[k] = set[k] or v end T.near(what, M.factor(s), want, .006) end
  near("nothing decided: exactly the shop it was", 1, {})
  near("cheap: as much in the end, but the goods go a quarter faster", 1, {price = 1}) T.ok("by a quarter", M.use(s) == 1.25, "x" .. M.use(s))
  near("dear with a middling name: less", .945, {price = 3}) near("dear with a good name in good streets", 1.27 * 1.12, {price = 3, good = 80, place = 80}) near("dear in bad streets", 1.35 * .525, {price = 3, place = 0})
  near("good goods sell better", 1.08, {grade = 3}) s.stock = 0 T.ok("and cost half as much again", T.need("goods")(s) == 270, "$" .. T.need("goods")(s)) s.grade = 1 T.ok("simple ones a third less", T.need("goods")(s) == 125 or T.need("goods")(s) == 126, "$" .. T.need("goods")(s))
  -- ten days of the clock for each price, the goods paid
  for i, name in ipairs(M.PRICES) do
    for _, k in ipairs({"rival", "ev", "staff", "manager"}) do s[k] = nil end s.price, s.grade, s.good, s.place = i, 2, 50, 50
    local came, paid = 0, 0
    for _ = 1, 10 do for h = 0, 23 do s.till = 0 if s.stock < .1 then paid = paid + T.need("goods")(s) * (1 - s.stock) s.stock = 1 end T.need("anHour")(h) came = came + s.till end end
    T.value("ten days, " .. name:lower(), string.format("$%d came in, $%d for goods, name %d", came, paid // 1, s.good))
    T.ok(name .. ": ten days bring something", came - paid > 500, "$" .. (came - paid) // 1) T.ok(name .. ": the name follows the price", i == 2 and s.good == 50 or i == 1 and s.good > 50 or i == 3 and s.good < 50, tostring(s.good))
  end
  T.emit("area_name", {area = "Somewhere", value = 72, known = true}) T.wait(60) T.ok("the streets around it count", s.place == 72, tostring(s.place))
end)

T.case("staff with a name", function()
  start()
  local s, M = open(4), more() T.set("at", 1, "=more") M.build()
  local a, b = M.candidates(s), M.candidates(s)
  T.ok("three people, the same all day", #a == 3 and a[1].name == b[1].name and a[3].wage == b[3].wage and a[1].name ~= a[2].name, a[1].name .. ", " .. a[2].name .. ", " .. a[3].name)
  T.press("Take on " .. a[1].name) T.ok("taken on", s.staff ~= nil and s.staff.name == a[1].name, s.staff and s.staff.name or "nobody")
  s.staff = {name = "Rosa", skill = 3, honest = 95, wage = 200} s.till, s.stock = 0, 1 T.need("anHour")(20)
  T.ok("the best add 38 %", s.till == math.floor(105 * 1.38 + .5), "$" .. s.till)
  s.till = 1000 T.mark() T.need("anHour")(3) T.ok("the wage in the evening, out of the till", s.till == 1000 + 145 - 200 and select(2, T.sent("expense")).sum == 200, "$" .. s.till)
  s.staff.honest, s.taken, s.short = 20, 0, 0 luck(.1) s.till, s.stock = 0, 1 local full = math.floor(105 * 1.38 * .76 + .5) T.need("anHour")(20)
  T.near("the wrong one: half of that hour never reaches the till", s.till, full / 2, 1) T.mark() T.need("anHour")(3) T.ok("in the evening it is short", T.told("short tonight"), T.notices())
  luck(.9) T.mark() M.aWord(s) T.ok("a word helps, once", s.staff.honest == 45 and T.told("won't happen again"), T.notices()) M.aWord(s) T.ok("not twice", s.staff.honest == 45, tostring(s.staff.honest))
  s.staff.warned, s.staff.honest = nil, 20 luck(.1) M.aWord(s) T.ok("or they go", s.staff == nil, "")
  s.staff = {name = "Rosa", skill = 1, honest = 95, wage = 200} luck(.5) for _ = 1, 2 do s.till, s.stock = 0, 0 T.need("anHour")(3) end T.ok("two evenings without a wage: gone", s.staff == nil, "")
  s.staff = {name = "Rosa", skill = 1, honest = 95, wage = 200} M.build() T.press("Let them go") T.ok("dismissed, and other people ask", s.staff == nil and M.candidates(s)[1].wage ~= nil and s.asked >= 1, tostring(s.asked))
end)

T.case("an event a day, two answers", function()
  start()
  local s, M = open(1), more() T.toggle("Rivals and protection money", true)
  local want = {inspection = {40, 56, 53}, late = {92, 50, 46}, regular = {16, 58, 47}, pipe = {66, 50, 50}, review = {21, 60, 42}, rival = {79, 54, 50}, gang = {106, 50, 50}}
  for _, e in ipairs(M.EVENTS) do
    s.good, s.till, s.stock, s.ev, s.owed, s.rival, s.safe = 50, 1000, .5, e.id, nil, nil, nil
    local sum = math.floor(M.price(s)) M.answer(s, true)
    T.ok(e.id .. ": the first answer costs, and helps", math.abs(sum - want[e.id][1]) <= 1 and math.abs(s.till - (1000 - sum)) <= 1 and s.good == want[e.id][2] and s.ev == nil, "$" .. sum .. ", name " .. s.good)
    s.good, s.till, s.stock, s.ev, s.owed, s.rival, s.safe = 50, 1000, .5, e.id, nil, nil, nil luck(.7) M.answer(s, false)
    T.ok(e.id .. ": the second is free this time", s.till == 1000 and s.good == want[e.id][3], "name " .. s.good .. ", $" .. s.till)
  end
  s.till, s.grade, s.ev = 1000, 1, "inspection" M.answer(s, false) T.ok("simple goods and no broom: a fine out of the till", s.till == 868, "$" .. s.till)
  s.till, s.ev = 0, "inspection" T.mark() M.answer(s, false) T.ok("an empty till: a bill", select(2, T.sent("bill")).amount == 132, "$" .. select(2, T.sent("bill")).amount) s.grade = 2
  s.till, s.ev = 0, "pipe" T.purse(20) T.mark() M.answer(s, true) T.ok("no money for the plumber: it stays open", s.ev == "pipe" and T.told("not paid"), T.notices()) T.purse(5000)
  -- through the phone
  s.ev, s.till = "review", 500 local c = contact("Food stand")
  T.ok("in Contacts", c.sub:find("worst place in town", 1, true) ~= nil and c.acts[1].text == "Invite them once more" and c.acts[2].text == "Take no notice", c.sub)
  T.emit("contact_call", {from = "business", id = "Food stand", act = "event a"}) T.wait(60) T.ok("answered by phone", s.ev == nil and s.till == 479, "$" .. s.till)
  -- by the clock
  T.toggle("Something happens each day", true) luck(.5) T.mark() s.ev = nil M.hour(10) T.wait(60) T.ok("at ten something happens, with a letter", s.ev ~= nil and T.sent("mail") == 1, tostring(s.ev))
  s.ev = "review" s.good = 50 M.hour(10) T.ok("no answer until the next day is the second one", s.good == 42, tostring(s.good))
  T.toggle("Something happens each day", false) s.ev = nil M.hour(10) T.ok("switched off: nothing", s.ev == nil, "")
  s.owed = {sum = 24, hours = 1} s.till = 100 M.hour(12) T.ok("the slate is paid the next day", s.till == 124 and s.owed == nil, "$" .. s.till)
end)

T.case("what a shop costs is told", function()
  start() T.mark() local s = open(2) local n, ev = T.sent("expense") T.ok("the opening", n == 1 and ev.sum == 5000 and ev.kind == "invest", tostring(ev and ev.sum))
  T.mark() T.press("Hire a manager ($" .. T.need("MANAGER") .. ")") T.wait(60) n, ev = T.sent("expense") T.ok("a manager", n == 1 and ev.sum == T.need("MANAGER"), tostring(ev and ev.sum))
  T.mark() T.press("Make it bigger") T.wait(60) n, ev = T.sent("expense") T.ok("a larger shop", n == 1 and ev.sum == 3000, tostring(ev and ev.sum))
  T.mark() T.emit("money_goal_ask", {}) T.wait(60) n, ev = T.sent("money_goal") T.ok("and what the next one costs", n == 1 and ev.sum == 5000 and ev.text == "A business: Kiosk", tostring(ev and ev.text))
end)

T.case("large shops, paid from the account", function()
  start()
  local old = open(1) T.emit("economy", {owe = 0, pay = .5, cost = 1.5, shops = 6, balance = 2}) T.wait(60)
  T.purse(1000, 200000) T.choose("Kind", 2) T.ok("the page shows the new price", T.says("Income a day, about") == "$3468", T.says("Income a day, about"))
  w.at = {x = HOME.x + 200, y = HOME.y, z = HOME.z} T.mark() T.press("Open it where I stand") tick()
  local s = shop(2) T.ok("a kiosk for $30,000 out of the account, no sales tax on it", s ~= nil and s.times == 6 and select(2, T.purse()) == 170000 and select(2, T.sent("untaxed")).amount == -30000, "$" .. select(2, T.purse()))
  s.stock, s.till = 1, 0 T.need("anHour")(12) T.ok("six times the income", s.till == 34 * 6, "$" .. s.till) T.ok("the old one is as it was", old.times == nil and old.till == 22, "$" .. old.till)
  T.ok("six times the till and the goods", T.need("holds")(s) == 9600 and T.need("goods")(s) == 2520, "$" .. T.need("holds")(s))
  s.till = 9000 T.set("at", 2, "=more") more().build() T.mark() T.press("Take the till to the bank") tick() local _, i = T.sent("income")
  T.ok("the till into the account, with its source", s.till == 0 and select(2, T.purse()) == 179000 and i.sum == 9000 and i.kind == "shop", "$" .. select(2, T.purse()))
  T.fakeVh("bank_add", function() return true, "asked for" end) s.till = 4000 T.press("Take the till to the bank") T.ok("on its way", s.till == 0 and T.need("deal", "=purse") ~= nil, "")
  T.set("till", 0, "=purse") tick() T.ok("the bank never booked it: it is in the till again", s.till == 4000 and T.need("deal", "=purse") == nil, "$" .. s.till)
  s.manager, s.due, s.till = true, 5, 4000 T.need("managers")() T.ok("the manager uses the bank", s.till == 0 and T.need("deal", "=purse") ~= nil and T.need("deal", "=purse").sum == 3400, "") T.set("deal", nil, "=purse") T.need("_ENV").vh.store.set("deal", nil)
  T.choose("Business", 2) T.purse(500, 5000) T.need("P") s.till = 0 T.fakeVh("bank_add", function(a) T.purse((T.purse()), select(2, T.purse()) + a) return true, "ok" end)
  T.press("Sell it") tick() T.ok("sold: half of the $30,000 into the account", #shops() == 1 and select(2, T.purse()) == 20000, "$" .. select(2, T.purse()))
end)

T.case("three large clubs share the customers; hours slept away", function()
  start() T.emit("economy", {pay = .5, cost = 1.5, shops = 6}) T.wait(60)
  for i = 1, 3 do shops()[i] = {kind = "club", name = "Club " .. i, x = HOME.x + i * 200, y = HOME.y, z = HOME.z, stock = 1, till = 0, earned = 0, times = 6} end
  T.need("anHour")(23) local sum = 0 for i = 1, 3 do sum = sum + shop(i).till end
  T.near("$3,060 in an hour: half of what is above $3,000", sum, 3030, 3) for i = 1, 3 do shop(i).level, shop(i).till = 2, 0 end
  T.need("anHour")(23) sum = 0 for i = 1, 3 do sum = sum + shop(i).till end T.near("grown to the end: $5,508 become $4,254", sum, 4254, 4)
  T.ok("the page says so", T.says("Customers"):find("$1254 less", 1, true) ~= nil, T.says("Customers"))
  for i = 1, 3 do shop(i).times, shop(i).till = nil, 0 end T.need("anHour")(23) sum = 0 for i = 1, 3 do sum = sum + shop(i).till end
  T.near("shops from before share nothing", sum, 918, 3) T.ok("nor does the page say it", T.says("Customers") == "enough for all your shops", T.says("Customers"))
  shops()[3] = nil shops()[2] = nil local s = shop(1) s.level = nil
  local function jump(hours) w.minute = w.minute - w.minute % 1440 + 1440 + 5 * 60 T.set("lastMinute", nil) tick() s.till, s.stock = 0, 1 w.minute = w.minute + hours * 60 tick() return s.till end
  T.need("stats").awake = 12 T.near("awake for twelve hours: a sleep counts, from five to five", jump(12), 0, 1)
  T.need("stats").awake = 12 T.set("rest", 0) T.near("twenty-three hours in bed: the last twelve of them", jump(23), 170 * 8, 3)
  T.near("and at once again: nothing", jump(23), 0, 1) hour(3) T.ok("three hours awake: three count", T.need("stats").awake == 3, tostring(T.need("stats").awake))
end)

T.case("behind the counter yourself", function()
  start()
  local s, M = open(1), more() T.need("P") local answers = {"right", "right", "right", "right", "right", "right"}
  local function round() for i = 1, 6 do T.till(3000, function() local v = M.serving() if v and v.next then v.next = vh.ticks() end tick(60) return T.panel() end) if i == 1 then T.shot("serving") end if not M.serving() then return end T.answer(answers[i]) T.wait(40) end T.till(2000, function() local v = M.serving() if v and v.next then v.next = 0 end tick(60) return not M.serving() end) end
  for kind, list in pairs(M.ORDERS) do local same = #list == 3 for _, o in ipairs(list) do same = same and #o == 4 end T.ok(kind .. ": three orders of its own, each with three answers", same, #list .. " orders") end
  T.purse(100) s.till, s.good = 0, 50 T.mark() M.serve(s) T.ok("it starts", M.serving() ~= nil, T.notices()) round()
  local _, j = T.sent("job_over") T.ok("six of six: $230 of tips, the bills in the till, a better name", T.purse() == 330 and s.till == 48 and s.good == 53 and j.stars == 5 and j.good, "$" .. T.purse() - 100 .. ", till $" .. s.till)
  T.mark() M.serve(s) T.ok("once in six hours", M.serving() == nil and T.told("once in six hours"), T.notices())
  s.served, s.till, s.good = nil, 0, 50 answers = {"right", "wrong", "wrong", "right", "wrong", "wrong"} answers[2] = nil answers = {"right"} M.serve(s)
  T.till(3000, function() local v = M.serving() if v and v.next then v.next = vh.ticks() end tick(60) return T.panel() end) T.answer("right") T.wait(40)
  T.purse(100) w.at.x = w.at.x + 40 tick() T.ok("you walk away: paid for what was done", M.serving() == nil and T.purse() == 138, "$" .. T.purse() - 100)
  w.at.x = HOME.x s.served = nil w.minute = 23 * 60 T.ok("closed at night", M.serveWhy(s) == "It is closed", tostring(M.serveWhy(s)))
end)

-- People: they stand where you really are, so that a picture shows them; where you stand is the test's word.
local function world(kind, off)
  start()
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", ped, true)
  local there = {x = at.x + 4, y = at.y, z = at.z}
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return e == ped and w.at or there end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return nil end) T.fakeVh("world_to_screen", function() return nil end) T.fakeVh("paused", function() return false end)
  T.set("others", {}, "=stage") T.toggle("People in the shop", true)
  w.at = {x = at.x + 4, y = at.y, z = at.z} T.choose("Kind", kind) T.press("Open it where I stand") tick()
  w.at = {x = at.x + 4 + (off or 20), y = at.y, z = at.z} T.later(function() T.need("M").stop() end)
  return shop(#shops()), at
end

T.case("somebody behind the counter", function()
  local s, at = world(1) local M = more()
  T.till(8000, function() tick(200) return M.keeper() end)
  local k = M.keeper() if not k then return T.game("a keeper comes when nobody looks", false, T.notices()) end
  T.ok("a keeper comes when nobody looks", k.shop == s and s.look ~= nil, tostring(s.look)) T.wait(3000) T.value("the posture at the counter", tostring(k.q.pose) .. ", " .. tostring(k.q.posed)) T.shot("the keeper")
  T.set("nextGuest", 0, "=more") tick(400) T.value("customers", #M.guests) T.ok("two customers at most", #M.guests <= 2, tostring(#M.guests)) T.shot("a customer")
  w.at = {x = s.x + 2, y = s.y, z = s.z} s.till = 300 T.purse(100) T.answer("use") T.wait(60) T.ok("they talk", T.panel() ~= nil and T.panel().kind == "talk", T.notices())
  T.answer("till") T.wait(60) T.ok("and hand over the till", T.purse() == 400 and s.till == 0, "$" .. T.purse())
  w.minute = 22 * 60 tick() T.ok("closed: they go home", M.keeper() == nil, "")
end)

T.case("robbers you can talk to", function()
  local s, at = world(1, 60) local M = more() local stats = T.need("stats")
  local function rob() M.heistOver() T.need("endHeist")() s.till, s.back = 900, nil w.at = {x = s.x + 60, y = s.y, z = s.z} T.need("startHeist")(s) T.need("heist").sum = 600 T.need("heist").till = vh.ticks() + 60000
    for _ = 1, 8 do tick(100) if T.get("robber", "=more") then break end end return T.get("robber", "=more") ~= nil end
  if not rob() then return T.game("a robber is there", false, T.notices()) end
  T.shot("a robber") w.at = {x = s.x + 15, y = s.y, z = s.z} tick() T.ok("near, but not beside them: nothing is decided yet", T.need("heist") ~= nil, T.notices())
  local function face(answer) w.at = {x = s.x + 3, y = s.y, z = s.z} T.mark() tick() T.answer(answer) T.wait(60) end
  face("pay") T.ok("pay a part: a third is gone, they leave", s.till == 700 and T.need("heist") == nil, "$" .. s.till)
  rob() luck(.2) face("stop") T.ok("put it down: they run, nothing is gone", s.till == 900 and T.told("dropped the bag"), T.notices())
  rob() luck(.95) face("stop") T.ok("or they grab it", s.till == 300, "$" .. s.till) luck(.5)
  rob() face("run") T.ok("let them run", s.till == 300 and T.told("nobody was hurt"), "$" .. s.till)
  rob() face("photo") T.ok("a photo: gone for now, and the city hears of it", s.till == 300 and s.back.sum == 600 and T.sent("news") == 1, "$" .. s.till)
  for _ = 1, 20 do M.hour(12) end T.ok("the next day it comes back", s.till == 900 and s.back == nil, "$" .. s.till)
  T.toggle("People in the shop", false) T.ok("without people: as it always was", not rob(), "") w.at = {x = s.x + 10, y = s.y, z = s.z} tick() T.ok("there in time, the till is safe", s.till == 900 and T.need("heist") == nil, "$" .. s.till)
end)

T.case("a brand, goods by van, and what Work hears", function()
  start()
  local M = more() local a = open(1) open(1, 70) open(2, 140) for _, s in ipairs(shops()) do s.good = 60 end
  local store = T.need("_ENV").vh.store local was = store.get("brand", nil) T.later(function() store.set("brand", was) end)
  a.good = 40 T.ok("one has a bad name: no brand", M.brandWhy() == "Food stand needs a better name", tostring(M.brandWhy())) a.good = 60
  names = {"Sunny Three"} T.set("at", 1, "=more") M.build() T.mark() T.press("Give all three one name") T.ok("three shops, one name, and it is news", T.says("Brand") == "Sunny Three" and T.sent("news") == 1, T.says("Brand"))
  T.near("a tenth more income", M.factor(a), 1.04 * 1.1, .001) a.good = 40 T.near("until one falls behind", M.factor(a), .96, .001) a.good = 60
  w.at = {x = a.x, y = a.y, z = a.z} T.toggle("People in the shop", true) T.mark() T.need("deliver")(a) T.wait(60) local n, v = T.sent("service_ask") T.ok("you stand there: a van brings the goods", n == 1 and v.kind == "delivery", n .. " asked")
  T.toggle("People in the shop", false) a.stock = .5 T.mark() T.emit("job_ask", {}) T.wait(100) local count, offer = T.sent("job_offer") T.ok("two jobs: serve, and fetch the goods", count == 2 and offer.id == "fetch" and offer.pay == 45, count .. " offers")
  T.emit("job_take", {from = "business", id = "fetch"}) T.wait(60) T.ok("taken from the board", T.need("run") ~= nil, T.notices()) T.need("endRun")()
end)

-- the last one: off in the middle of a robbery and a trip
T.case("switched off and on again", function()
  start()
  local s = open(1) open(2, 100)
  s.till, s.stock = 640, 0
  T.press("Fetch the goods myself, half price")
  luck(0) T.slide("Robberies, chance a day", 40) w.at.x = HOME.x + 5000 tick() hour(1)
  T.ok("a robbery and a trip at once", T.need("heist") ~= nil and T.need("run") ~= nil, T.notices())
  T.mark()
  T.part("business", false)
  T.ok("nobody is led anywhere any more", T.sent("guide_off") == 2, T.sent("guide_off") .. " times")
  T.part("business", true)
  T.ok("both businesses are there, with till and shelves", #shops() == 2 and shop(1).till == 640 and #T.need("marks") == 2 and T.need("heist") == nil, #shops() .. " businesses, $" .. tostring(shop(1) and shop(1).till))
  for i = #shops(), 1, -1 do table.remove(shops(), i) end
end)
