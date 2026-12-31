-- Test of Small businesses (docs/mod-tests.md): opening, an hour of the clock for each kind, goods, the till, the manager, robbers
-- and the way there and back. Where you stand, the clock, the rain and the luck are stand-ins.
local KINDS, cfg = T.need("KINDS"), T.need("cfg")
local HOME = {x = 20000.0, y = 20000.0, z = 5.0}
local w = {}                                                 -- at, minute, rain, wanted, mission, car, ms, exists, dead
local names = {}

local function shops() return T.need("shops") end
local function shop(i) return shops()[i or 1] end
local function tick(ms) T.set("nextTick", 0) T.till(400, function() return T.get("nextTick") > 0 end) T.wait(ms or 150) end                        -- the mod looks once a second: at once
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
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return 1 + w.minute // 1440 end)      -- after 23:59 comes the next day, as in the game
  T.fakeVh("paused", function() return w.paused or false end)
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

local function sellIt() T.press("Sell it") T.press("Sell it") end      -- it asks first: the second press within ten seconds sells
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
  w.car, w.wanted = nil, 1 no("while wanted", "not while the police are after you")
  w.wanted, w.mission = 0, true no("in a mission", "not during a mission")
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
  T.mark() sellIt()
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
  s.order, w.wanted = nil, 1 no("while wanted", "not while the police are after you") w.wanted = 0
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
  T.ok("the car is gone, and what is paid for comes by van", T.need("run") == nil and T.told("the car is gone") and s.order ~= nil, T.notices()) s.order = nil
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
  s.till = 100 T.purse(0) sellIt()
  T.ok("half of the $7,000 you put in, and the till", T.purse() == 3600 and #shops() == 0, "$" .. T.purse())
  T.purse(100000) open(1) T.purse(0) sellIt()
  T.ok("a new one: half its price", T.purse() == 1250 and #T.need("marks") == 0, "$" .. T.purse())
  T.purse(100000) s = open(5) s.till = 3000 T.purse(0, 0) sellIt() T.till(3000, function() tick(60) return #shops() == 0 end)
  T.ok("a night club: more than a wallet takes at once, so all $13,000 go into the account", T.purse() == 0 and select(2, T.purse()) == 13000 and #shops() == 0, "$" .. T.purse() .. " and $" .. select(2, T.purse()))
  -- one press sold a shop for good. It asks first, and names the sum that is booked
  T.purse(100000) s = open(1) s.till = 40 T.purse(0, 0) T.mark() T.press("Sell it")
  T.ok("the first press only asks, with the sum", #shops() == 1 and T.purse() == 0 and T.told("sell " .. s.name .. " for $1290? Press Sell it again"), T.notices())
  s.till = 50 T.mark() T.press("Sell it")
  T.ok("the sum changed meanwhile: it asks again, with the new one", #shops() == 1 and T.told("for $1300?"), T.notices())
  T.wait(10500) T.mark() T.press("Sell it")
  T.ok("ten seconds later a press is a first press again", #shops() == 1 and T.told("for $1300?"), T.notices())
  T.press("Sell it") T.ok("the second press sells, for the sum that was named", #shops() == 0 and T.purse() == 1300, "$" .. T.purse())
  -- what the police still hold after a robbery went with the shop for nothing
  T.purse(100000) s = open(1) s.till = 0 s.back = {sum = 800, hours = 20} T.purse(0, 0) sellIt()
  T.ok("sold while the police still hold $800 of its till: that is in the price", #shops() == 0 and T.purse() == 1250 + 800, "$" .. T.purse())
  -- the setting: a small shop for $5,000 at most, as before 1.1
  T.toggle("A sale pays all a shop is worth", false)
  T.purse(100000) s = open(5) s.till = 3000 T.purse(0, 0) sellIt()
  T.ok("the setting off: a night club brings $5,000 into the wallet, as it was", T.purse() == 5000 and select(2, T.purse()) == 0 and #shops() == 0, "$" .. T.purse() .. " and $" .. select(2, T.purse()))
  T.toggle("A sale pays all a shop is worth", true)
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
  T.purse(0) sellIt() T.ok("Sell it sells that one", #shops() == 1 and shop(1).name == "Kiosk", "left: " .. shop(1).name)
end)

T.case("roads of the real game", function()
  local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
  local road = vh.road_near({x = at.x + 500.0, y = at.y, z = at.z})
  T.value("a road 500 m from here", type(road) == "table" and string.format("%.0f m beside it", math.sqrt((road.x - at.x - 500) ^ 2 + (road.y - at.y) ^ 2)) or "none")
  local found = T.need("dealerRoad")(at)          -- as the trip itself looks for one
  local far = found and math.sqrt((found.x - at.x) ^ 2 + (found.y - at.y) ^ 2)
  T.game("a dealer finds a road, 90 m away or more", found ~= nil and far > 90, found and string.format("%.0f, %.0f, %.0f m away", found.x, found.y, far) or "none, you are at " .. string.format("%.0f, %.0f", at.x, at.y))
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
  start() T.fakeVh("better", {running = function(id) return id == "economy" end}) 
  local s, M = open(1), more() T.toggle("Rivals and protection money", true)
  local want = {inspection = {40, 56, 53}, late = {92, 50, 46}, regular = {16, 58, 47}, pipe = {66, 50, 50}, review = {21, 60, 42}, rival = {79, 54, 50}, road = {53, 50, 50}, gang = {106, 50, 50}}
  for _, e in ipairs(M.EVENTS) do
    s.good, s.till, s.stock, s.ev, s.owed, s.rival, s.safe = 50, 1000, .5, e.id, nil, nil, nil
    local sum = math.floor(M.price(s)) M.answer(s, true)
    T.ok(e.id .. ": the first answer costs, and helps", math.abs(sum - want[e.id][1]) <= 1 and math.abs(s.till - (1000 - sum)) <= 1 and s.good == want[e.id][2] and s.ev == nil, "$" .. sum .. ", name " .. s.good)
    s.good, s.till, s.stock, s.ev, s.owed, s.rival, s.safe, s.slump = 50, 1000, .5, e.id, nil, nil, nil, nil luck(.7) M.answer(s, false)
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
  sellIt() tick() T.ok("sold: half of the $30,000 into the account", #shops() == 1 and select(2, T.purse()) == 20000, "$" .. select(2, T.purse()))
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

T.case("hours you wait through count like hours slept", function()      -- Home and sleep: the clock runs on fast, hour by hour
  start()
  local s, stats = open(1), T.need("stats")
  local function wait(hours) for _ = 1, hours do T.emit("waiting", {from = "home", on = true, left = 60}) T.wait(60) hour() end T.emit("waiting", {from = "home", on = false, left = 0}) T.wait(60) end
  luck(0) T.slide("Robberies, chance a day", 40)
  tick() stats.awake = 2 s.stock = 1 wait(4)
  T.ok("awake for two hours: two of four count", stats.awake == 0 and s.till > 0 and s.till <= 2 * 22, "$" .. s.till .. ", awake " .. tostring(stats.awake))
  T.ok("no robbers meanwhile", T.need("heist") == nil, "a chance of 40 %, and the worst of luck")
  luck(.5) local had = s.till wait(3)
  T.ok("waiting on brings nothing", s.till == had and stats.awake == 0, "$" .. s.till)
  hour() T.ok("the hour it ended in is one of those", stats.awake <= 1, tostring(stats.awake))
  local before, awake = s.till, stats.awake hour(2)
  T.ok("then every hour lived counts again", s.till > before and stats.awake == awake + 2, "$" .. s.till .. ", awake " .. tostring(stats.awake))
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
  w.at.x = HOME.x s.served, s.good, s.till = nil, 50, 0 M.serve(s) tick() T.mark() w.mission = true tick() w.mission = nil T.wait(60) do local k, v = T.sent("job_over") T.ok("a mission takes you from the counter: nobody blames you", M.serving() == nil and (k == 0 or v.why == "cut short") and s.good == 50, k .. " " .. tostring(v and v.why)) end
  s.served, s.good = nil, 50 M.serve(s) T.till(3000, function() local v = M.serving() if v and v.next then v.next = vh.ticks() end tick(60) return T.panel() end) T.answer("right") T.wait(40) do local ca, ba = vh.cash_add, vh.bank_add T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "no" end) T.purse(100) T.mark() s.stock = 0 tick() T.till(2000, function() local v = M.serving() if v and v.next then v.next = 0 end tick(60) return not M.serving() end) T.fakeVh("cash_add", ca) T.fakeVh("bank_add", ba) end
  T.ok("tips that neither the wallet nor the account takes lie in the till", M.serving() == nil and s.till >= 38, "$" .. tostring(s.till)) s.stock, s.till = 1, 0
  w.at.x = HOME.x s.served = nil answers = {"right", "right", "right", "right", "right", "right"} do local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) M.serve(s) round() T.ok("a full wallet: the tips go into the account", vh.bank() == bank + 230, vh.bank() - bank) end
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
  local s, at = world(1) local M = more() T.toggle("Staff and customers with troubles", false)      -- plain customers only
  T.till(8000, function() tick(200) return M.keeper() end)
  local k = M.keeper() if not k then return T.game("a keeper comes when nobody looks", false, T.notices()) end
  T.ok("a keeper comes when nobody looks", k.shop == s and s.look ~= nil, tostring(s.look)) T.wait(3000) T.value("the posture at the counter", tostring(k.q.pose) .. ", " .. tostring(k.q.posed)) T.shot("the keeper")
  T.set("nextGuest", 0, "=more") tick(400) T.value("customers", #M.guests) T.ok("two customers at most", #M.guests <= 2, tostring(#M.guests)) T.shot("a customer")
  w.at = {x = s.x + 2, y = s.y, z = s.z} s.till = 300 T.purse(100) T.answer("use") T.wait(60) T.ok("they talk", T.panel() ~= nil and T.panel().kind == "talk", T.notices())
  T.answer("till") T.wait(60) T.ok("and hand over the till", T.purse() == 400 and s.till == 0, "$" .. T.purse())
  w.minute = 22 * 60 tick() T.ok("closed: they go home", M.keeper() == nil, "")
end)

T.case("the inspector and somebody who asks for work, in the shop", function()
  local s, at = world(1) local M = more() T.set("custody", false, "=rules")
  s.check = {kind = "till", who = "Mr Renner", till = T.need("S").day()} T.set("at", 0, "=rules") T.set("nextGuest", vh.ticks() + 1e9, "=more")
  T.till(3000, function() T.set("at", 0, "=rules") tick(200) return T.get("visit", "=rules") end) local v = T.get("visit", "=rules") if not v then return T.game("the inspector comes when nobody looks", false, T.notices()) end
  T.ok("the inspector comes when nobody looks", v.shop == s and v.q.name == "Mr Renner", v.q.name) T.shot("the inspector")
  w.at = {x = s.x + 2, y = s.y, z = s.z} T.need("L").talk(s, v.q) T.wait(60) T.answer("book") T.wait(60) T.ok("they looked and are content", s.check == nil and s.good == 55, tostring(s.good))
  T.till(9000, function() tick(300) return T.get("visit", "=rules") == nil end) T.ok("and go", T.get("visit", "=rules") == nil, "") w.at = {x = s.x + 20, y = s.y, z = s.z}
  T.till(8000, function() tick(200) return M.keeper() end) if not M.keeper() then return T.game("the keeper is there", false, "") end
  T.set("nextGuest", 0, "=more") T.till(3000, function() tick(200) return M.guests[1] end) local g = M.guests[1] if not g then return T.game("somebody asks for work", false, "") end
  local names = {} for _, c in ipairs(M.candidates(s)) do names[c.name] = true end T.ok("somebody asks for work", names[g.name] == true, g.name)
  T.answer("use") T.wait(60) T.answer("yes") T.wait(60) T.ok("taken on in the shop", s.staff ~= nil and s.staff.name == g.name, s.staff and s.staff.name)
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

T.case("an older save: what is undone", function()                -- how a load is told and asked about: parts/car-trade/test.lua
  local R = T.need("receipts") local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty)
  local function kinds() local t = {} for i, e in ipairs(R.list) do t[i] = e.kind .. " " .. e.sum end return table.concat(t, ", ") end
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  start() empty() local s = open(1) T.ok("a shop, written down with its price", kinds() == "shop 2500" and R.list[1].what == s.name, kinds()) undo() T.ok("undone: no shop, no marker", #shops() == 0 and #T.need("marks") == 0 and #R.list == 0, kinds())
  s = open(1) names = {"Bay stand"} T.press("Give it a name") T.wait(50) undo() T.ok("with another name since then: found all the same", #shops() == 0 and #R.list == 0, kinds())
  s = open(1) empty() s.stock = .2 T.press("Order goods") T.press("Put up a camera ($1200)") T.press("Make it bigger") T.wait(50)
  T.ok("goods, a camera, more room", #R.list == 3 and s.order == 3 and s.camera and s.level == 1, kinds()) hour(3) undo(2) T.ok("only what came after the save", s.level == 0 and not s.camera and s.stock > .5 and #R.list == 1, kinds())
  undo() T.ok("the goods as well", s.stock <= .2 and s.order == nil and #R.list == 0, tostring(s.stock))
  s.till, s.level = 40, 1 T.purse(9000) sellIt() T.wait(50) T.ok("sold", #shops() == 0 and #R.list == 1 and R.list[1].sum < 0, kinds()) undo()
  T.ok("undone: yours again, as large as it was", #shops() == 1 and shop(1).level == 1 and shop(1).till == 40 and #T.need("marks") == 1, #shops() .. " shops")
end)

-- ---------------------------------------------------------------- what came with 0.5 (rules.lua, folk.lua)
local function rules() return T.need("L") end
local function folk() return T.need("F") end
local function today(plus) return T.need("S").day() + (plus or 0) end
local function days(n)                                       -- the calendar goes on; the clock stays
  local day = today() + n
  T.fakeVh("paused", function() return false end)
  T.set("custody", false, "=rules")
  T.need("S").day = function() return day end
  T.need("_ENV").vh.store.set("town", nil)
  T.need("_ENV").vh.store.set("checked", day)                -- no check by chance
  tick() T.wait(60)
end
local function calendar() local S = T.need("S") local was = S.day T.later(function() S.day = was end) end
local function counter(id, act, kind) T.mark() T.emit("office_do", {from = "business", id = id, act = act, clerk = "Ms Moreau", kind = kind}) T.wait(900) local n, a = T.sent("office_said") return n == 1 and a or nil end

T.case("a new shop is registered: at the counter or by phone", function()
  start()
  T.mark() local s = open(1) T.wait(60)
  local n, c = T.sent("office_case") T.ok("the town hall has a matter", n >= 1 and c.office == "town" and c.id == "reg:" .. s.id and c.acts[1].right == "$100" and c.due == today(7), n .. " cases")
  local _, m = T.sent("mail") T.ok("the letter says what to do", m.text:find("within 7 days, that is $100. By phone it is $125", 1, true) ~= nil, m.text)
  local _, st = T.sent("business_state") T.ok("the others hear of the shop", st.count == 1 and st.registered == 0 and st.worth == 1250 and st.list[1].id == s.id and st.list[1].kind == "food", tostring(st.count))
  T.purse(50) local a = counter(c.id, "register") T.ok("no money: the clerk says so", a and a.ok == false and not rules().registered(s), a and a.text)
  T.purse(500) a = counter(c.id, "register") local _, e = T.sent("expense")
  T.ok("at the counter $100", a and a.ok == true and T.purse() == 400 and rules().registered(s) and e.sum == 100 and e.what == "registration of Food stand" and e.from == "business" and e.t == T.need("S").minute(), a and a.text)
  T.ok("and the matter is gone", T.sent("office_case_drop") == 1, T.effects()) a = counter(c.id, "register") T.ok("twice is no use", a and a.ok == false and T.purse() == 400, a and a.text)
  T.purse(9000) local b = open(2, 100) T.purse(1000) T.mark() T.emit("contact_call", {from = "business", id = "Kiosk", act = "register"}) T.wait(60) T.ok("by phone a quarter more", T.purse() == 750 and rules().registered(b), "$" .. T.purse())
  T.mark() T.emit("contact_call", {from = "business", id = "Kiosk", act = "register"}) T.wait(60) T.ok("not twice", T.purse() == 750 and T.told("on the list already"), T.notices())
  for _, v in ipairs({5, {}, {from = "business"}, {from = "business", id = 7, act = {}}, {from = "business", id = "reg:none", act = "register"}}) do T.emit("office_do", v) T.emit("may", v) T.emit("tone", v) T.emit("custody", v) end T.wait(900) T.ok("rubbish does nothing", T.purse() == 750 and #shops() == 2, "$" .. T.purse())
  -- a fee on its way through the bank, and the shop is sold in those seconds: the fee would be paid for nothing. It cannot be sold then
  T.purse(9000) local third = open(3, 200) third.times = 6 T.choose("Business", 3) T.purse(0, 50000)      -- a large one: its fees go through the account
  T.fakeVh("bank_take", function() return true, "asked for" end)      -- the bank takes its time
  T.mark() T.emit("contact_call", {from = "business", id = third.name, act = "register"}) T.wait(60)
  T.ok("the fee is on its way", T.need("deal", "=purse") ~= nil and T.need("deal", "=purse").kind == "law" and not rules().registered(third), T.notices())
  T.mark() sellIt()
  T.ok("not sold meanwhile, and it says why", #shops() == 3 and T.told("not sold: Your last payment is still on its way"), T.notices())
  T.mark() T.set("till", 0, "=purse") tick()
  T.ok("the bank never booked the fee: not registered, and it says so", not rules().registered(third) and T.told("did not book the fee") and T.need("deal", "=purse") == nil, T.notices())
end)

T.case("not registered: a letter, a fine, and then the office does it", function()
  start() T.fakeVh("better", {running = function(id) return id == "economy" end}) calendar() local s = open(1) s.till = 1000 T.purse(0)
  days(7) T.ok("on the last day nothing", (s.law.step or 0) == 0 and s.till == 1000, tostring(s.law.step))
  T.mark() days(1) T.ok("the day after: a letter, no money", s.law.step == 1 and s.till == 1000 and T.sent("mail") == 1, T.notices())
  T.emit("custody", {on = true}) T.wait(60) s.law.by = today(-3) local by = s.law.by T.emit("custody", {on = false}) T.wait(60) T.ok("the days in a cell are not counted", s.law.by == today(2), tostring(s.law.by - by)) s.law.by = today(5)
  T.mark() days(6) T.ok("five days later: a fine out of the till", s.law.step == 2 and s.till == 950, "$" .. s.till)
  T.mark() days(6) local _, b = T.sent("bill") T.ok("then the office does it itself, for a bill", rules().registered(s) and b.amount == 150 and b.from == "Trade office" and b.t ~= nil, T.notices())
  T.mark() days(20) T.ok("and that was all", s.till == 950 and T.sent("bill") == 0 and #shops() == 1, "$" .. s.till)
  T.purse(9000) s = open(2, 100) s.law.by = today(400) days(1) T.ok("an older save: the clock went back, the days start again", s.law.by <= today(7), tostring(s.law.by - today()))
  T.toggle("Town hall, licences and checks", false) s.law.by = today(-9) days(1) T.ok("switched off: nobody asks", rules().registered(s) and (s.law.step or 0) == 0, tostring(s.law.step)) T.toggle("Town hall, licences and checks", true)
  shops()[1] = {kind = "bar", name = "Old bar", x = 0, y = 0, z = 0, stock = 1, till = 0} T.wait(1100) tick() T.ok("a shop from before: registered, with its licence", rules().registered(shop(1)) and rules().licensed(shop(1)) and more().factor(shop(1)) == 1, "")
end)

T.case("a licence for alcohol", function()
  start() T.fakeVh("better", {running = function(id) return id == "economy" end}) calendar() local s = open(4) s.law.reg, s.law.aby = true, today(3) s.till = 0
  T.ok("a new bar runs for now", more().factor(s) == 1, tostring(more().factor(s))) days(4) T.ok("then a letter", s.law.astep == 1 and more().factor(s) == 1, tostring(s.law.astep))
  T.mark() days(6) T.near("then a fine, and soft drinks only", more().factor(s), .6, .001) T.ok("the fine as a bill", select(2, T.sent("bill")).amount == 420, "$" .. select(2, T.sent("bill")).amount)
  T.emit("may", {id = "nothing", ok = false})
  T.purse(5000) T.emit("office_ask", {}) T.wait(60) T.need("_ENV").vh.after(100, function() T.emit("may", {id = "business:alc:" .. T.get("question", "=rules"), ok = false, why = "You have a conviction for violence", help = "Wait a year"}) end)
  local a = counter("alc:" .. s.id, "licence") T.ok("the record speaks against it: the reason, and a way", a and not a.ok and a.text:find("conviction for violence. Wait a year. Take on somebody", 1, true) ~= nil and T.purse() == 5000, a and a.text)
  s.staff = {name = "Rosa", skill = 1, honest = 80, wage = 60} a = counter("alc:" .. s.id, "name") T.ok("in the name of who works there, half as much again", a and a.ok and T.purse() == 5000 - 1260 and s.alc == "Rosa", a and a.text) s.staff = nil
  T.near("the taps run again", more().factor(s), 1, .001)
  T.purse(9000) local k = open(2, 100) k.law.reg = true T.purse(1000) T.emit("contact_call", {from = "business", id = "Kiosk", act = "licence"}) T.wait(900) T.ok("a kiosk may have one: 8 % more", k.alc == true and T.purse() == 625, "$" .. T.purse()) T.near("in the income", more().factor(k), 1.08, .001)
  T.purse(9000) local w = open(3, 200) w.law.reg = true T.purse(1000) T.emit("contact_call", {from = "business", id = "Car wash", act = "licence"}) T.wait(900) T.ok("a car wash needs none", not w.alc and T.purse() == 1000, "$" .. T.purse())
end)

T.case("somebody looks at the till and the kitchen", function()
  start() calendar() local L = rules() local s = open(1) s.law, s.till = nil, 500
  local function check(kind, name) s.check = {kind = kind, who = name, till = today()} s.till, s.good = 500, 50 end
  T.ok("nothing wrong", #L.wrong(s, "till") == 0 and #L.wrong(s, "hygiene") == 0, table.concat(L.wrong(s, "hygiene"), ", "))
  check("hygiene", "Ms Okafor") L.judge(s, "book") T.ok("a sticker for the door, a better name", s.good == 55 and s.sign == today() and s.till == 500 and s.check == nil, tostring(s.good))
  s.grade, s.clean = 1, today(-20) T.ok("cheap goods and no cloth", #L.wrong(s, "hygiene") == 2, table.concat(L.wrong(s, "hygiene"), ", "))
  check("hygiene", "Ms Okafor") L.judge(s, "book") T.ok("two faults, half a fine in a relaxed town", s.till == 447 and s.good == 46, "$" .. s.till) check("hygiene", "Ms Okafor") L.judge(s, "own") T.ok("said it yourself: half of it", s.till == 474, "$" .. s.till)
  check("hygiene", "Mr Lindqvist") L.judge(s, "book") T.ok("the kind one lets a small thing pass", s.till == 474, "$" .. s.till)
  T.purse(100) s.till = 0 L.clean(s) T.ok("cleaned for $13", T.purse() == 87 and s.clean == today() and #L.wrong(s, "hygiene") == 1, "$" .. T.purse()) L.clean(s) T.ok("once a day", T.purse() == 87, "$" .. T.purse()) s.grade = nil
  -- the talk
  T.purse(1000) check("till", "Mr Renner") L.talk(s) T.ok("they say who they are", T.panel() ~= nil and T.panel().kind == "talk", T.notices()) T.answer("coffee") T.wait(60) T.ok("a coffee", T.panel().text:find("my feet", 1, true) == nil and T.panel().text:find("My feet", 1, true) ~= nil, T.panel().text)
  luck(.5) T.answer("money") T.wait(60) local _, e = T.sent("expense") T.ok("tired: takes it", s.check == nil and T.purse() == 974 and e.kind == "dark", "$" .. T.purse())
  check("till", "Ms Doyle") L.talk(s) T.mark() T.answer("money") T.wait(60) local _, d = T.sent("deed") T.ok("strict: does not, and it is told", s.check == nil and T.purse() == 948 and d.what == "bribe" and d.seen == "officer" and s.till == 447, "$" .. s.till)
  check("till", "Ms Doyle") L.talk(s) T.answer("later") T.wait(60) T.ok("tomorrow, once", s.check.till == today(1) and s.check.later, "") T.emit("contact_call", {from = "business", id = "check:" .. s.id, act = "book"}) T.wait(60) T.ok("answered by phone", s.check == nil and s.till == 500, "$" .. s.till)
  s.check = {kind = "till", who = "Ms Doyle", till = today()} T.mark() days(1) T.ok("nobody answered: they looked alone", s.check == nil and T.told("without you"), T.notices())
  L.check(s, "till") T.ok("announced", s.check ~= nil and contact(s.check.who) ~= nil, T.notices()) T.press("Say what is not in order") T.ok("and answered on the page", s.check == nil, "")
end)

T.case("staff with something on their mind", function()
  start() calendar() local s, F = open(1), folk() T.set("at", 1, "=more")
  local function has(id, sum) s.staff = {name = "Rosa", skill = 2, honest = 60, wage = 50, days = 12} s.trouble, s.till, s.good = nil, 300, 50 F.trouble(s, id, sum) end
  for id, t in pairs(F.TROUBLES) do has(id, 80) for _, a in ipairs(t.answers) do has(id, 80) local why, text = F.solve(s, a.id) T.ok(id .. ", " .. a.id .. ": answered", why == nil and type(text) == "string" and s.trouble == nil, tostring(why or text)) T.wait(60) end end
  has("rise") T.mark() T.wait(60) local c = contact("Rosa") T.ok("in Contacts, with a name", c and c.sub == "Works at Food stand, asks for a rise" and #c.acts == 3, c and c.sub)
  T.emit("contact_call", {from = "business", id = c.id, act = "yes"}) T.wait(60) T.ok("a rise of 12 %", s.staff.wage == 56 and s.staff.honest == 70, "$" .. s.staff.wage)
  has("rise") F.solve(s, "once") T.ok("once: a day and a half out of the till", s.till == 225, "$" .. s.till) has("rise") F.solve(s, "no") s.trouble = nil F.trouble(s, "rise") F.solve(s, "no") T.wait(60) T.ok("twice no: gives notice", s.staff == nil, "")
  has("ill") F.solve(s, "unpaid") T.near("ill: the shop runs without them", more().factor(s), 1, .001) s.till, s.stock = 300, 0 T.need("anHour")(20) T.ok("the wage rests", s.till == 300 and s.staff.ill == 1, "$" .. s.till) T.need("anHour")(20) T.ok("and they are back", s.staff.ill == nil and s.staff.nopay == nil, "")
  has("ill") F.solve(s, "come") T.near("half as good, coughing", more().factor(s), 1.11 * .988, .01) T.ok("the health office would see it", #rules().wrong(s, "hygiene") == 1, "")
  has("stole", 80) s.staff.got = 80 F.solve(s, "keep") T.ok("it is back in the till, and they stay", s.till == 380 and s.staff.warned and s.staff.got == 0, "$" .. s.till)
  has("stole", 80) T.mark() F.solve(s, "police") T.wait(60) T.ok("the police: gone, and the money comes tomorrow", s.staff == nil and s.back.sum == 80 and select(2, T.sent("deed")).what == "reported_theft", "") for _ = 1, 20 do more().hour(12) end T.ok("and it does", s.till == 380 and s.back == nil and T.told("Rosa had it at home"), T.notices())
  has("fear") s.till = 0 T.purse(10) T.ok("no money, no bonus", F.solve(s, "bonus") ~= nil and s.trouble ~= nil, "") s.trouble.day = today(-2) F.newDay(s, today()) T.ok("no answer for two days is the last one", s.trouble == nil, "")
  s.staff = {name = "Rosa", skill = 2, honest = 20, wage = 50, days = 3, got = 100} luck(.1) F.newDay(s, today()) T.ok("somebody saw it", s.trouble and s.trouble.id == "stole" and s.trouble.sum == 100, s.trouble and s.trouble.id) luck(.5)
  T.toggle("Staff and customers with troubles", false) s.trouble = nil F.trouble(s, "ill") T.ok("switched off: nothing", s.trouble == nil, "") T.toggle("Staff and customers with troubles", true)
end)

T.case("hired by a short talk", function()
  start() local s, M = open(1), more() T.set("at", 1, "=more") T.toggle("People in the shop", true) M.build() local c = M.candidates(s)[1]
  T.press("Take on " .. c.name) T.wait(60) T.ok("they introduce themselves", s.staff == nil and T.panel() ~= nil and T.panel().name == c.name, T.notices()) T.answer("past") T.wait(60) T.answer("can") T.wait(60) T.ok("two questions, two answers", T.panel() ~= nil and s.staff == nil, T.panel() and T.panel().text)
  T.answer("less") T.wait(60) T.answer("yes") T.wait(60) T.ok("taken on, for what was agreed", s.staff and s.staff.name == c.name and (s.staff.wage == c.wage or s.staff.wage == math.max(10, math.floor(c.wage * .9 + .5))), s.staff and "$" .. s.staff.wage)
  s.staff = nil M.interview(s, 2) T.answer("no") T.wait(60) T.ok("or not", s.staff == nil, "") M.interview(s, 2) T.answer(nil, "timeout") T.wait(60) T.ok("no answer is no", s.staff == nil, "")
end)

T.case("complaints, regulars and a week", function()
  start() calendar() local s, F = open(1), folk()
  local function fuss(lie, good) s.fuss, s.good, s.till, s.regs = nil, good or 50, 300, {} F.complain(s) s.fuss.lie = lie or nil end
  fuss() luck(.1) F.settle(s, "back") T.ok("money back: $11, a better name, and a regular", s.till == 289 and s.good == 54 and #s.regs == 1 and s.fuss == nil, "$" .. s.till) luck(.5)
  fuss() F.settle(s, "out") T.ok("shown the door: six points", s.good == 44, tostring(s.good)) fuss(true) local text = F.settle(s, "look") T.ok("asked around: a lie", s.fuss ~= nil and text:find("try it everywhere", 1, true) ~= nil and F.settle(s, "look") == nil, text) F.settle(s, "out") T.ok("then the door is right", s.good == 51, tostring(s.good))
  fuss(false, 80) F.settle(s, "sorry") T.ok("sorry, from a good shop", s.good == 82, tostring(s.good)) fuss(false, 20) F.settle(s, "sorry") T.ok("from a poor one", s.good == 17, tostring(s.good))
  fuss() local c = contact(s.fuss.name) T.ok("in Contacts", c and #c.acts == 4 and c.say ~= nil, c and c.say) T.emit("contact_call", {from = "business", id = c.id, act = "back"}) T.wait(60) T.ok("answered there", s.fuss == nil, "")
  fuss() s.fuss.day = today(-2) F.newDay(s, today()) T.ok("no answer: five points", s.fuss == nil and s.good == 45, tostring(s.good))
  s.good, s.regs = 50, {{name = "Walt", met = 3}, {name = "Imani", met = 0}} T.near("two regulars: 4 % more", more().factor(s), 1.04, .001) s.till = 800 T.ok("they tell you what they see", F.sawWhat(s):find("till is so full", 1, true) ~= nil, F.sawWhat(s))
  -- the week
  s.regs, s.wk, s.price, s.good, s.tight = {}, nil, 2, 50, nil T.set("lost", 0)
  for _ = 1, 7 do for h = 9, 20 do s.stock = 0 T.need("anHour")(h) end end T.ok("a week with empty shelves is a bad one", s.tight == 7 and T.told("the shelves were empty too often") and s.good < 50, T.notices()) T.ok("goods cost a tenth more", math.abs(T.need("goods")(s) - 198) <= 1, "$" .. T.need("goods")(s))
  s.wk, s.tight = nil, nil T.mark() for _ = 1, 7 do for h = 9, 20 do s.stock, s.till = 1, 0 T.need("anHour")(h) end end T.ok("an ordinary week says nothing", s.tight == nil and not T.told("week at"), T.notices())
end)

T.case("paid is paid: a stop on the way, a new name while the bank books", function()
  start() local s = open(1) s.stock = 0 T.purse(1000) T.need("run") T.press("Fetch the goods myself, half price") local r = T.need("run")
  w.at = {x = r.x, y = r.y, z = r.z} w.car = 7 tick() T.ok("loaded for $90", T.purse() == 910 and r.state == "back" and T.need("_ENV").vh.store.get("fetching", nil) ~= nil, "$" .. T.purse())
  w.dead = true tick() w.dead = nil T.ok("you die on the way: the dealer sends it", T.need("run") == nil and s.order == 3 and T.need("_ENV").vh.store.get("fetching", nil) == nil, T.notices()) s.order, w.car = nil, nil
  T.emit("economy", {pay = 1, cost = 1, shops = 6}) T.wait(60) T.purse(1000, 100000) w.at = {x = HOME.x + 200, y = HOME.y, z = HOME.z} T.choose("Kind", 2) T.press("Open it where I stand") tick() local k = shop(2)
  T.fakeVh("bank_add", function() return true, "asked for" end) k.manager, k.due, k.till, k.earned = true, 1, 6000, 0 local had = T.need("stats").earned T.need("managers")() T.ok("the manager is on the way to the bank", k.till == 0 and k.earned == 5100, "$" .. k.till)
  T.choose("Business", 2) names = {"Corner shop"} T.press("Give it a name") T.set("till", 0, "=purse") tick() T.ok("never booked: all of it is back, under the new name", k.name == "Corner shop" and k.till == 6000 and k.earned == 0 and T.need("stats").earned == had, "$" .. k.till)
  names = {"Food stand"} T.press("Give it a name") T.ok("two shops cannot have one name", k.name == "Corner shop", k.name)
  T.mark() k.till = 0 s.till = 100 w.at = {x = HOME.x, y = HOME.y, z = HOME.z} T.press("Collect the till here") local _, i = T.sent("income") T.ok("a booking says from whom, what and when", i.from == "business" and i.what == "the till of Food stand" and i.t == T.need("S").minute(), tostring(i.what))
end)

T.case("a friend behind the counter", function()
  start() while #shops() > 0 do table.remove(shops()) end
  T.mark() T.emit("shop_help", {id = "f1", name = "Ana"}) T.wait(60) T.ok("no shop, no answer", T.sent("shop_helped") == 0)
  local s = open(1) local was = more().factor(s)
  T.emit("shop_help", {id = "f2", name = "Ana"}) T.wait(60) local n, a = T.sent("shop_helped") T.ok("they stand at the food stand", n == 1 and a.id == "f2" and a.ok and a.place == s.name, a and a.place)
  T.near("a tenth more today", more().factor(s) / was, 1.1, .001)
  T.mark() T.emit("shop_help", {id = "f3", name = "Ben"}) T.wait(60) n, a = T.sent("shop_helped") T.ok("a second one: no, with the reason", n == 1 and a.ok == false and a.why ~= nil, a and a.why)
  s.hand = s.hand - 1 T.near("tomorrow it is over", more().factor(s), was, .001)
end)

-- the last one: off in the middle of a robbery and a trip
T.case("a street stall: goods, haggling, an inspector", function()
  start() local parts = {["city-services"] = true} T.fakeVh("better", {running = function(id) return parts[id] == true end})
  local X = T.need("T") X.close() X.my().left, X.my().met = {}, 0 T.purse(1000) local street = 50
  local math_ = T.need("_ENV", "=stall").math T.need("_ENV", "=stall").math = setmetatable({random = function(a, b) return b and a or a == 100 and street or a and 1 or 0.5 end}, {__index = math_}) T.later(function() T.need("_ENV", "=stall").math = math_ X.close() end)
  local said T.fakeVh("talk", function(o) said = o return 77 end) T.fakeVh("note_close", function() end)
  local function come() local o = X.open() o.next = vh.ticks() X.tick(vh.ticks()) return o end
  local function say(id) local o = said said = nil o.on_answer(id) end
  T.ok("no permit yet", not X.allowed() and X.status() == "none", X.status()) T.emit("city_permit", {kind = "stall", till = T.need("S").day() + 6}) T.wait(60) T.ok("the town hall gave one", X.allowed() and X.status() == "for 7 days", X.status())
  w.car = true T.ok("not from a car", X.why() == "On foot only") w.car = nil w.minute = 1230 T.ok("not at night", X.why() ~= nil) w.minute = 600
  T.press("Put up the stall here") T.wait(60) local o = X.open() T.ok("it stands, the goods are paid", o ~= nil and T.purse() == 970 and o.left == 12, "$" .. T.purse())
  come() T.ok("somebody names a price", said ~= nil and said.options[1].right == "$9", said and said.text) say("take") T.ok("sold", o.sold == 1 and T.purse() == 979 and o.left == 11, "$" .. T.purse())
  come() say("more") T.ok("a little more", o.sold == 2 and T.purse() == 991, "$" .. T.purse()) come() say("dear") T.ok("too much: they walk on", o.sold == 2 and o.met == 3)
  o.look = 1 come() T.ok("the inspector sees the permit", said.name == "Inspector" and #said.options == 2, said.text) say("show") T.ok("and goes", X.open() == o)
  T.mark() w.at.x = HOME.x + 30 X.tick(vh.ticks()) T.ok("walked away: packed up, the goods stay yours", X.open() == nil and X.my().left.mango == 10) T.ok("your own table: closing early is no job broken off", select(2, T.sent("job_over")).why == "cut short", tostring(select(2, T.sent("job_over")).why)) w.at.x = HOME.x
  T.emit("city_permit", {kind = "stall", till = T.need("S").day() - 1}) T.wait(60) T.press("Put up the stall here") T.wait(60) T.ok("only what is missing is paid", T.purse() == 986, "$" .. T.purse()) o = X.open() o.look = 0 T.mark() come() T.ok("without a permit", #said.options == 3, said.text) say("pay") T.wait(800)
  T.ok("a fine, a letter, and it is over", X.open() == nil and T.purse() == 806 and T.sent("letter") == 1, "$" .. T.purse())
  T.press("Put up the stall here") T.wait(60) o = X.open() o.look = 0 come() say("run") T.ok("run: the goods are gone", X.open() == nil and X.my().left.mango == nil, "$" .. T.purse())
  X.my().met = 12 T.ok("a dozen a day", X.why() == "Enough for today, the street has seen you") w.minute = w.minute + 1440 X.my().day = -1 T.ok("and tomorrow again", X.why() == nil, tostring((X.why())))
  T.emit("town_rule", {id = "quiet", till = T.need("S").day() + 5}) T.wait(60) T.ok("closing time at eleven costs a bar", X.factor({kind = "bar"}) == 0.85 and X.factor({kind = "food"}) == 1) T.mark() T.emit("town_rule_ask", {}) T.wait(60) T.ok("it says what it obeys", T.sent("town_rule_obey") >= 1) T.emit("town_rule", {}) T.wait(60) T.ok("over", X.factor({kind = "bar"}) == 1)
  T.emit("city_permit", {kind = "stall", till = T.need("S").day() + 1}) T.wait(60) T.mark() T.emit("contacts_ask", {}) T.wait(60) local _, c = T.sent("contacts") T.ok("in Contacts with a permit", c and c.list[#c.list].id == "stall") T.toggle("Street stall", false) T.wait(200) T.ok("off: no row", T.row("Put up the stall here") == nil) T.toggle("Street stall", true) T.wait(200)
end)

T.case("Economy says that life costs more: the rows are written anew with it", function()
  start() open(1) tick() hour(1) T.set("priced", 1000, "=rules")
  T.emit("economy", {cost = 1.5, pay = 1}) tick() T.wait(1300)
  T.ok("the new prices", T.need("priced", "=rules") == 1500, tostring(T.need("priced", "=rules")))
  local made, real = 0, T.need("M", "=rules").build T.need("M", "=rules").build = function() made = made + 1 real() end T.later(function() T.need("M", "=rules").build = real end)
  T.emit("economy", {cost = 1, pay = 1}) tick() T.wait(1300) T.ok("and the page with them", made > 0, made)
end)

-- ---------------------------------------------------------------- a storm, and a robbery you cannot come to (away.lua)
local function quiet() local S = T.need("S") T.keep(S) S.mayCall = function() return not w.busy end T.later(function() for _, k in ipairs({"cell", "bed", "fare"}) do T.set(k, -1e9, "=away") end T.set("work", nil, "=away") T.set("storm", false, "=away") end) end
local function say(event, v) T.emit(event, v) T.wait(60) end
T.case("a storm shuts the shops", function()
  start() quiet() local s = open(1) s.stock, s.till = 1, 0 tick() hour(1) T.ok("an hour as always", s.till == 22, "$" .. s.till)
  T.mark() say("storm_state", {state = "warning", name = "storm", level = 1}) T.ok("a warning: still open", T.notices() == "" and T.says("Food stand"):find("open", 1, true) == 1, T.says("Food stand"))
  say("storm_state", {state = "on", name = "storm", level = 1}) T.ok("the storm: they say that the shutters are down", T.told("The shutters are down") and T.says("Food stand"):find("shut, a storm", 1, true) == 1, T.says("Food stand"))
  local stock = s.stock hour(3) T.ok("nothing is sold, nothing is used", s.till == 22 and s.stock == stock, "$" .. s.till) luck(0) s.till = 900 T.need("robbers")(12) T.ok("nobody robs it", T.need("heist") == nil and s.till == 900 and s.raid == nil, "") luck(.5)
  T.ok("no street stall", T.need("T").why() == "Not in this storm", tostring(T.need("T").why())) T.mark() say("storm_state", {state = "on", name = "storm", level = 2}) T.ok("told once", T.notices() == "", T.notices())
  T.toggle("Shut in a storm", false) T.ok("switched off: open", T.says("Food stand"):find("open", 1, true) == 1, T.says("Food stand")) T.toggle("Shut in a storm", true)
  s.till = 0 T.mark() say("storm_state", {state = "over", name = "storm", level = 1}) hour(1) T.ok("over: open as always", T.told("We open again") and s.till == 22, "$" .. s.till)
  s.till = 900 T.need("startHeist")(s) T.mark() say("storm_state", {state = "on", name = "storm", level = 1}) T.ok("in the middle of a robbery: it is over, nothing is gone", T.need("heist") == nil and s.till == 900 and T.sent("guide_off") == 1, T.notices()) say("storm_state", {state = "over"})
end)

T.case("robbed while you cannot come", function()
  while T.panel() do T.answer(nil, "closed") end start() quiet() local s = open(1) w.at.x = HOME.x + 400 local robbers = T.need("robbers") local lost = T.need("stats").robbed
  local function rob() s.till, s.raid, s.back = 800, nil, nil luck(0, 100) robbers(12) end
  local function panel() T.set("nextTick", 0) T.till(1500, function() return T.panel() ~= nil end) return T.panel() end
  T.mark() say("custody", {on = true, place = "x"}) rob() T.ok("in a cell: no alarm, less is gone", T.need("heist") == nil and s.till == 600 and s.raid.sum == 200 and T.sent("guide_to") == 0 and T.need("stats").robbed == lost + 1, T.notices())
  tick() T.ok("nobody rings a cell", T.panel() == nil, "") say("custody", {on = false}) w.busy = true tick() T.ok("nor when it is no time for it", T.panel() == nil, "") w.busy = nil
  T.ok("afterwards they tell you", panel() ~= nil and T.panel().kind == "call" and T.panel().text:find("while they had you locked up", 1, true) ~= nil and T.panel().text:find("$200", 1, true) ~= nil, T.panel() and T.panel().text) s.good = 50 T.answer("yes") T.wait(60) T.ok("a kind word is remembered", s.raid == nil and s.good == 52, tostring(s.good))
  tick() T.ok("once", T.panel() == nil, "") say("hospital_state", {id = 1, who = "player", state = "arrived"}) rob() T.ok("in hospital", s.raid ~= nil and s.raid.why == "bed", "") say("hospital_state", {id = 1, who = "player", state = "over"})
  T.need("save")() panel() luck(0, 30) T.mark() T.answer("no") T.wait(60) T.ok("they saw a face: it may come back", s.back ~= nil and s.back.sum == 200 and T.told("a drawing of him"), T.notices()) luck(.5)
  say("job_on", {from = "city-careers", id = "refuse", on = true}) rob() T.ok("at work", s.raid ~= nil and s.raid.why == "work", "") s.raid = nil say("job_on", {from = "city-careers", id = "refuse", on = false}) say("with", {from = "taxi", kind = "fare", n = 1}) rob() T.ok("with a fare in the car", s.raid ~= nil, "") say("with", {from = "taxi", kind = "fare", n = 0})
  T.need("A").keeper(s, {}) T.wait(60) T.ok("at the counter it comes first", T.panel() and T.panel().kind == "talk" and T.panel().text:find("They were here", 1, true) ~= nil, "") luck(0, 90) T.answer("face") T.wait(60) T.ok("nobody saw a face", s.raid == nil and s.back == nil and T.told("caps, scarves, gloves"), T.notices())
  rob() T.ok("free again: the alarm as always", T.need("heist") ~= nil and s.till == 800, "") T.need("endHeist")() T.toggle("No alarm when you cannot come", false) say("custody", {on = true, place = "x"}) rob() T.ok("switched off: as it was", T.need("heist") ~= nil, "") T.toggle("No alarm when you cannot come", true)
end)

-- ---------------------------------------------------------------- the audit of 1.1: money that moves, and the clock
T.case("the clock is set back, or jumps by days: no income for that", function()
  start()
  local s = open(1) s.stock = 1 T.need("stats").awake = 12
  w.minute = 15 * 60 T.set("lastMinute", nil) T.set("rest", 0) tick() s.till = 0
  w.minute = 12 * 60 tick()                                  -- a mission sets its own time: three hours back
  T.ok("three hours back are not 21 hours on", s.till == 0, "$" .. s.till)
  hour(1) T.ok("from there the clock earns as always", s.till == 22, "$" .. s.till)
  s.till = 0 w.minute = w.minute + 3 * 1440 tick()
  T.ok("three days at once: nothing", s.till == 0, "$" .. s.till)
  hour(1) T.ok("and on it goes", s.till == 22, "$" .. s.till)
  s.till, s.stock = 0, 1 T.need("stats").awake = 12 w.minute = w.minute + 10 * 60 tick()      -- 14:00 to midnight
  T.ok("over midnight the day goes on: the six open hours of ten", s.till == 6 * 22, "$" .. s.till)
  s.till = 0 w.paused = true w.minute = w.minute + 9 * 60 tick() w.paused = nil
  T.ok("while the game stands nothing is counted", s.till == 0, "$" .. s.till)
end)

T.case("a pause, another body: behind the counter", function()
  start()
  local s, M = open(1), more()
  M.serve(s) tick() T.ok("behind the counter", M.serving() ~= nil and T.task("business") ~= nil, T.notices())
  T.purse(100) T.emit("player_spawned", {}) T.wait(60) tick()
  T.ok("another body: the line at the top is gone, and no tips go into the other pocket", M.serving() == nil and T.task("business") == nil and T.purse() == 100, tostring(T.task("business")) .. ", $" .. T.purse())
  s.served = nil M.serve(s) tick() w.paused = true T.mark() tick() w.paused = nil
  T.ok("the game stands: nobody sends you home", M.serving() ~= nil, T.notices())
  M.endServe() s.served = nil
  w.mission = true T.ok("in a mission: the reason", M.serveWhy(s) == "Not during a mission" and T.need("T").why() == "Not during a mission", tostring(M.serveWhy(s))) w.mission = nil
  w.wanted = 1 T.ok("wanted: the reason", M.serveWhy(s) == "Not while the police are after you" and T.need("T").why() == "Not while the police are after you", tostring(M.serveWhy(s))) w.wanted = 0
end)

T.case("a sale on its way: the till is in the price and stays where it is", function()
  start() T.emit("economy", {pay = 1, cost = 1, shops = 6}) T.wait(60)
  T.purse(1000, 200000) T.choose("Kind", 1) T.press("Open it where I stand") tick() local s = shop(1)
  if not s then return T.ok("a large food stand", false, T.notices()) end
  s.till = 3000 T.choose("Business", 1) T.purse(0, 50000)
  T.fakeVh("bank_add", function() return true, "asked for" end)      -- the bank takes its time
  T.mark() sellIt()
  T.ok("the price with the till is on its way", #shops() == 1 and T.need("deal", "=purse") ~= nil and T.need("deal", "=purse").sum == 7500 + 3000, T.notices())
  T.mark() T.press("Collect the till here")
  T.ok("the till can't be collected meanwhile, and it says why", T.purse() == 0 and s.till == 3000 and T.told("is being sold"), "$" .. T.purse() .. "; " .. T.notices())
  s.ev = "pipe" T.mark() more().answer(s, true) T.ok("nor does it pay the plumber", s.till == 3000 and s.ev == "pipe" and T.told("not paid"), "$" .. s.till) s.ev = nil
  T.mark() T.set("till", 0, "=purse") tick()
  T.ok("the bank never booked it: it is still yours, with its till", #shops() == 1 and s.till == 3000 and T.told("is not sold"), T.notices())
  T.press("Collect the till here") T.ok("now the till is yours to take", T.purse() == 3000 and s.till == 0, "$" .. T.purse())
end)

T.case("a sale on its way, and you die or are arrested: sold once, paid once", function()
  start() T.emit("economy", {pay = 1, cost = 1, shops = 6}) T.wait(60)
  T.purse(1000, 200000) T.choose("Kind", 1) T.press("Open it where I stand") tick() local s = shop(1)
  if not s then return T.ok("a large food stand", false, T.notices()) end
  s.till = 3000 T.choose("Business", 1) T.purse(0, 50000)
  local host = T.need("_ENV").vh
  local add, later = host.bank_add, nil                   -- the bank takes its time: the booking comes when the test says so
  T.fakeVh("bank_add", function(sum, why) later = function() return add(sum, why) end return true, "asked for" end)
  sellIt()
  T.ok("the price is on its way", #shops() == 1 and later ~= nil and T.need("deal", "=purse") ~= nil, T.notices())
  T.emit("player_died", {}) T.wait(60) T.emit("player_spawned", {}) T.emit("custody", {on = true}) T.wait(100) tick()
  T.ok("you die, wake up and sit in a cell: it is still yours, and nothing is paid", #shops() == 1 and select(2, T.purse()) == 50000 and T.purse() == 0, "$" .. select(2, T.purse()))
  later() tick() tick()
  T.ok("the bank books it: sold once, the whole price once", #shops() == 0 and select(2, T.purse()) == 60500 and T.purse() == 0, #shops() .. " shops, $" .. select(2, T.purse()))
  T.mark() tick(5)
  T.ok("and nothing comes a second time or goes back", select(2, T.purse()) == 60500 and T.need("deal", "=purse") == nil, "$" .. select(2, T.purse()))
  T.emit("custody", {on = false}) T.wait(60)
end)

T.case("the till at the bank: income when the account shows it; a pay-in taken back", function()
  start() T.emit("economy", {pay = 1, cost = 1, shops = 6}) T.wait(60)
  T.purse(1000, 200000) T.choose("Kind", 1) T.press("Open it where I stand") tick() local s = shop(1)
  if not s then return T.ok("a large food stand", false, T.notices()) end
  local real, ins = T.need("_ENV").vh.bank_add, T.need("ins") for i = #ins, 1, -1 do ins[i] = nil end      -- tills collected in the cases before
  T.fakeVh("bank_add", function() return true, "asked for" end)
  s.till = 4000 T.mark() more().toBank(s)
  T.ok("on its way: no income is told yet", s.till == 0 and T.sent("income") == 0, T.sent("income") .. " times")
  T.set("till", 0, "=purse") tick() T.ok("never booked: no income at all, the till is back", T.sent("income") == 0 and s.till == 4000, T.sent("income") .. " times, $" .. s.till)
  T.fakeVh("bank_add", real) T.mark() more().toBank(s) T.till(3000, function() tick(60) return T.sent("income") > 0 end)
  local n, i = T.sent("income") T.ok("booked: told once, with the sum", n == 1 and i.sum == 4000 and s.till == 0, n .. " times")
  -- the wallet: the game takes a pay-in back afterwards
  while #shops() > 0 do table.remove(shops()) end T.emit("economy", {pay = 1, cost = 1, shops = 1}) T.wait(60) T.purse(100000) s = open(1)
  s.till = 300 T.purse(0) T.press("Collect the till here") T.ok("collected", T.purse() == 300 and s.till == 0, "$" .. T.purse())
  local gone = {id = 9, mod = "business", pot = "cash", sum = -300, why = "did not go through"}
  T.emit("ledger_new", {id = 8, mod = "economy", pot = "cash", sum = -300, why = "did not go through"}) T.emit("ledger_new", {id = 7, mod = "business", pot = "cash", sum = 300, why = "Till of Food stand"}) T.wait(60)
  T.ok("the bookings of others, and those that went through, change nothing", s.till == 0, "$" .. s.till)
  T.mark() T.emit("ledger_new", gone) T.wait(60) T.ok("the game took it back: it is in the till again", s.till == 300 and T.told("in the till again"), "$" .. s.till .. "; " .. T.notices())
  T.emit("ledger_new", gone) T.wait(60) T.ok("once", s.till == 300, "$" .. s.till)
  s.till = 200 T.press("Collect the till here") ins[#ins].at = vh.ticks() - 61000 T.emit("ledger_new", {id = 10, mod = "business", pot = "cash", sum = -200, why = "did not go through"}) T.wait(60)
  T.ok("a minute later it is no longer this till's booking", s.till == 0, "$" .. s.till)
end)

T.case("the manager waits for the end of a mission; taken in on the way back from the dealer", function()
  start() quiet()
  local s = open(1) s.manager, s.due, s.till, s.stock = true, 40, 800, 1
  T.purse(0) w.mission = true T.need("managers")() T.ok("in a mission he does not come", T.purse() == 0 and s.due == 40 and s.till == 800, "$" .. T.purse())
  w.mission = nil T.need("managers")() T.ok("afterwards he does", T.purse() == 680 and s.till == 0, "$" .. T.purse()) s.manager, s.due = nil, nil
  s.stock = 0 T.purse(1000) T.press("Fetch the goods myself, half price") local r = T.need("run")
  w.at = {x = r.x, y = r.y, z = r.z} w.car = 7 tick() T.ok("loaded", T.purse() == 910 and r.state == "back", "$" .. T.purse())
  T.mark() say("custody", {on = true, place = "x"}) tick()
  T.ok("taken in on the way: what is paid for comes by van", T.need("run") == nil and s.order == 3 and T.told("the dealer sends the goods"), T.notices())
  say("custody", {on = false}) w.car = nil
end)

T.case("a street stall: a fine the game does not book, an envelope", function()
  start() local parts = {["city-services"] = true} T.fakeVh("better", {running = function(id) return parts[id] == true or id == "economy" end})
  local X = T.need("T") X.close() X.my().left, X.my().met = {}, 0 T.purse(1000)
  local math_ = T.need("_ENV", "=stall").math T.need("_ENV", "=stall").math = setmetatable({random = function(a, b) return b and a or a == 100 and 50 or a and 1 or 0.5 end}, {__index = math_}) T.later(function() T.need("_ENV", "=stall").math = math_ X.close() end)
  local said T.fakeVh("talk", function(o) said = o return 77 end) T.fakeVh("note_close", function() end)
  T.emit("city_permit", {kind = "stall", till = T.need("S").day() - 1}) T.wait(60)
  local function inspector() T.press("Put up the stall here") T.wait(60) local o = X.open() o.look = 0 o.next = vh.ticks() X.tick(vh.ticks()) return o end
  local o = inspector() if not o or not said then return T.ok("an inspector asks for the permit", false, T.notices()) end
  local take = T.need("_ENV").vh.cash_take
  T.fakeVh("cash_take", function() return false, "the last booking is still being processed" end)
  local had = T.purse() T.mark() said.on_answer("pay") T.wait(800)
  local n, b = T.sent("bill")
  T.ok("the game refuses the booking: a bill, and no expense nobody paid", n == 1 and b.amount == 180 and T.sent("expense") == 0 and T.purse() == had and X.open() == nil, n .. " bills, " .. T.sent("expense") .. " expenses")
  T.fakeVh("cash_take", take) X.my().left, X.my().met = {}, 0 T.purse(1000) said = nil o = inspector()
  had = T.purse() T.mark() said.on_answer("bribe") T.wait(60)
  local m, e = T.sent("expense")
  T.ok("an envelope is told as what it is", T.purse() == had - 40 and m == 1 and e.kind == "dark" and e.sum == 40 and X.open() == o, "$" .. had - T.purse() .. ", " .. m .. " expenses")
end)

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
