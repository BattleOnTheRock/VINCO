-- Economy & money balancer outside the game (plain Lua 5.4 with a stand-in "vh").
-- Run: runner.exe tests/economy_test.lua <folder of the mod>
local folder = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local function game(saved, set, cash)
  local g = {now = 1000, cash = cash or 1000, bank = 0, clock = 10 * 1440 + 600, saved = saved or {}, logs = {}, status = {}, action = {}, on = {}, events = {}, queue = {}, dark = false, model = 0xAB}
  local vh = {}
  vh.native = function(name)
    if name == "PLAYER::PLAYER_PED_ID" then return 7 end
    if name == "CLOCK::GET_CLOCK_DAY_OF_MONTH" then return g.clock // 1440 end
    if name == "CLOCK::GET_CLOCK_HOURS" then return g.clock % 1440 // 60 end
    if name == "CLOCK::GET_CLOCK_MINUTES" then return g.clock % 60 end
    if name == "CAM::IS_SCREEN_FADED_OUT" then return g.dark end
    if name == "PED::GET_VEHICLE_PED_IS_USING" then return g.car or 0 end
    if name == "VEHICLE::GET_PED_IN_VEHICLE_SEAT" then return g.driver or 7 end
    if name == "ENTITY::GET_ENTITY_SPEED" then return g.speed or 0 end
    if name == "_UNNAMED::_0xA0567FFC02A30D36" then return g.phone or -1 end
    if name == "PLAYER::GET_PLAYER_WANTED_LEVEL" then return g.wanted or 0 end
    return false
  end
  vh.model_name = function() return "Banshee", "vehicle" end
  vh.read_file = function(name)                   -- without more.lua the part works as before 0.5; these two are only pieces of main.lua
    local f = (name == "invest.lua" or name == "card.lua") and io.open(folder .. "/" .. name, "rb")
    if f then local text = f:read("a") f:close() return text end
  end
  vh.model_key = function(e) return e == 7 and g.model or e end
  vh.ticks = function() return g.now end
  vh.log = function(t) g.logs[#g.logs + 1] = t end
  vh.notify = vh.log
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, g)
  vh.has = function() return true end
  vh.units = function() return "metric" end
  vh.draw_rect = function() end
  g.texts = {}
  vh.draw_text = function(t) g.texts[#g.texts + 1] = t end
  vh.cash, vh.bank = function() return g.cash end, function() return g.bank end
  -- the game books a moment later
  vh.cash_take = function(a) assert(math.type(a) == "integer" and a >= 1 and a <= 20000, "amount " .. tostring(a)); if g.cash < a then return false, "not enough" end g.queue[#g.queue + 1] = -a return true end
  vh.cash_add = function(a) assert(math.type(a) == "integer" and a >= 1 and a <= 5000); g.queue[#g.queue + 1] = a return true end
  g.held = {}
  local function bank(sign) return function(a)
    assert(math.type(a) == "integer" and a >= 1 and a <= 2000000)
    if g.refuse then return false, "refused" end
    g.held[#g.held + 1] = sign * a return true, "moved"
  end end
  vh.bank_take, vh.bank_add = bank(-1), bank(1)
  vh.emit = function(e, v) g.events[#g.events + 1] = {e, v} end
  vh.on = function(e, fn) g.on[e] = fn end
  vh.on_stop = function(fn) g.stop = fn end
  vh.on_frame = function(fn) g.frame = fn end
  vh.store = {get = function(k, d) if g.saved[k] == nil then return d end return g.saved[k] end, set = function(k, v) g.saved[k] = v end}
  vh.page = function()
    local p = {}
    for _, f in ipairs({"section", "help", "info"}) do p[f] = function() end end
    p.status = function(_, l, fn) g.status[l] = fn end
    p.action = function(_, l, fn) g.action[l] = fn end
    p.choice = function(_, l, _, _, fn) g.choice = g.choice or {}; g.choice[l] = fn end
    p.settings = function(_, list) g.cfg = {}; for _, d in ipairs(list) do g.cfg[d.id] = d.default end; for k, v in pairs(set or {}) do g.cfg[k] = v end; return g.cfg end
    return p
  end
  local f = assert(io.open(folder .. "/main.lua", "rb"))
  local src = f:read("a"); f:close()
  assert(load(src, "economy", "t", setmetatable({vh = vh}, {__index = _G})))()
  function g.run(seconds)
    for _ = 1, seconds do
      g.now = g.now + 1000
      if #g.held > 0 then g.bank = g.bank + table.remove(g.held, 1) end
      if #g.queue > 0 then g.cash = g.cash + table.remove(g.queue, 1) end
      g.frame()
    end
  end
  function g.day() for _ = 1, 24 do g.clock = g.clock + 60; g.run(1) end end
  function g.me() return g.saved[string.format("who_%X", g.model)] end
  function g.open() local s = 0; for _, b in ipairs(g.me() and g.me().bills or {}) do s = s + b.left end return s end
  function g.bill() return "bill:" .. (g.me() and g.me().bills[1] and g.me().bills[1].id or 0) end      -- the page of the oldest
  g.run(1)
  return g
end
local FREE = {life = 1, tax = 0, grow = false, keep = 0, sales = 0, fees = false, watch = 1, duty = false}
local function with(t) local o = {}; for k, v in pairs(FREE) do o[k] = v end; for k, v in pairs(t) do o[k] = v end; return o end

local g = game(nil, FREE)
g.on.bill("bill", {from = "St. Vitus", what = "emergency room", amount = 600, kind = "medical"}); g.run(12)
expect(g.cash == 400 and g.open() == 0, "a bill is collected from the wallet")
g.on.bill("bill", {from = "St. Vitus", what = "surgery", amount = 1000}); g.run(12)
expect(g.cash == 0 and g.open() == 600, "not enough: the rest stays a debt")
g.cash = 200; g.run(12); expect(g.cash == 0 and g.open() == 400, "new money is collected as soon as it is there")
expect(g.me().inToday == 200 and g.me().outToday == 0, "our own bookings are neither income nor spending: in " .. g.me().inToday .. ", out " .. g.me().outToday)
g.day(); g.day(); expect(g.open() == 415, "late after two days: $15 fee")
g.day(); expect(g.open() == 415 + 9, "then 2 % a day")
expect(g.me().score < 600, "the credit score falls: " .. g.me().score)
do                                                -- when a bill is late and what that costs are settings; the defaults are the numbers of before
  local x = game(nil, with({lateAfter = 4, lateFee = 40}), 0); x.on.bill("bill", {from = "St. Vitus", what = "a cast", amount = 100}); x.run(12)
  x.day(); x.day(); x.day(); expect(x.open() == 100, "late after four days, as set: nothing on top after three ($" .. x.open() .. ")")
  x.day(); expect(x.open() == 140, "the fourth day: the fee that was set, $40 ($" .. x.open() .. ")")
  x.day(); expect(x.open() == 143, "then the interest ($" .. x.open() .. ")")
  x = game(nil, with({lateFee = 0}), 0); x.on.bill("bill", {from = "St. Vitus", what = "a cast", amount = 100}); x.run(12); x.day(); x.day()
  expect(x.open() == 100 and x.me().bills[1].age == 2, "a fee of $0: late, and nothing on top")
end
local again = game(g.saved, FREE, 0); again.run(2); expect(again.open() == 424, "a debt outlives a restart")
again.model = 0xCD; again.run(2); expect(again.open() == 0, "the other character does not owe it")

g = game({}, with({tax = 10})); g.run(3); g.cash = 2000; g.run(3); g.day(); g.run(10)
expect(g.cash == 1900, "10 % tax on $1,000: " .. g.cash)
g.bank = 0; g.day(); local c = g.cash; g.bank, g.cash = 500, g.cash - 500; g.day(); expect(g.cash == c - 500, "moving money to the bank is taxed with nothing")
g = game(nil, with({life = 3})); g.day(); g.run(10); expect(g.cash == 975, "modest living: $25 a day")
g = game(nil, with({life = 3, grow = true})); g.bank = 99000; g.run(1); g.dark = true; g.run(1); g.dark = false; g.day(); g.run(10); expect(g.cash == 950, "with $100,000 it costs twice: " .. g.cash)
g = game(nil, FREE); g.action["Take out or cancel health insurance"](); g.on.bill("bill", {from = "Clinic", what = "surgery", amount = 500, kind = "medical"}); g.run(12)
expect(g.cash == 900, "insured: 20 % of the bill"); g.day(); g.run(10); expect(g.cash == 870, "the insurance costs $30 a day")

g = game(nil, FREE); g.action["Take the loan"](); g.run(3)
expect(g.cash == 2000 and g.me().inToday == 0, "a loan of $1,000 is no income")
g.action["Take the loan"](); g.run(3); expect(g.cash == 2000, "one loan at a time")
for _ = 1, 10 do g.day() end; g.run(20)
expect(g.me().loan == nil and g.cash < 1000 and g.cash > 750, "paid back in ten days, interest " .. 1000 - g.cash)
g = game(nil, with({loan = 4})); g.action["Take the loan"](); g.run(3); expect(g.cash == 1000, "score 600: no $5,000")
g = game(nil, FREE); g.cash = 0; g.on.bill("bill", {from = "X", what = "y", amount = 1500}); g.action["Declare bankruptcy"](); expect(g.open() == 1500, "no bankruptcy under $2,000")
g.on.bill("bill", {from = "X", what = "y", amount = 1500}); g.cash = 70; g.action["Declare bankruptcy"](); g.run(3)
expect(g.open() == 0 and g.cash == 0 and g.me().score == 300, "bankruptcy: debts and cash gone")
g.cash = 100; g.action["Take the loan"](); g.run(2); expect(g.cash == 100, "no loan after it")
for i = 1, 30 do g.on.bill("bill", {from = "X", what = "bill " .. i, amount = 10000}) end; expect(#g.me().bills <= 20, "the list has an end")
for _, bad in ipairs({5, {}, {amount = -5}, {amount = "x"}, {amount = 0 / 0}}) do expect(pcall(g.on.bill, "bill", bad), "nonsense is no bill") end
g = game(nil, FREE); g.dark = true; g.cash = 50000; g.run(2); g.dark = false; g.run(3); expect(g.me() == nil or g.me().inToday == 0, "a loaded save is no income")
-- sales tax: on top of each purchase, cents add up
g = game(nil, with({sales = 7})); g.run(2); g.cash = g.cash - 100; g.run(5); expect(g.cash == 893, "a purchase of $100: $7 of tax on its own, " .. g.cash)
g.run(20); expect(g.cash == 893, "the tax itself is not taxed")
g.cash = g.cash - 10; g.run(5); expect(g.cash == 883, "$0.70 is not taken yet"); g.cash = g.cash - 10; g.run(5); expect(g.cash == 872, "but adds up: " .. g.cash)
g.bank = 300; g.run(3); g.bank = 200; g.run(5); expect(g.cash == 865, "paid with the bank card: taxed as well")
g.cash, g.bank = g.cash - 200, g.bank + 200; g.run(5); expect(g.cash == 665, "a deposit is no purchase")
g.cash = g.cash - 200; g.run(1); g.bank = g.bank + 200; g.run(5); expect(g.cash == 465, "not even when the two arrive a second apart: " .. g.cash)
g.on.bill("bill", {from = "Clinic", what = "x", amount = 100}); g.run(20); expect(g.cash == 365, "bills are without it")
-- a home: neither shopping nor income, and no questions about the money
g = game(nil, with({sales = 7, watch = 3})); g.bank = 900000; g.run(5); g.me().inToday, g.me().suspicion = 0, 0
g = game(g.saved, with({sales = 7, watch = 3})); g.bank = 900000; g.run(5)
local cash, bills = g.cash, g.open(); g.on.untaxed("untaxed", {amount = -300000}); g.bank = g.bank - 300000; g.run(6)
expect(g.cash == cash and g.open() == bills, "a home for $300,000: no sales tax")
g.on.untaxed("untaxed", {amount = 250000}); g.bank = g.bank + 250000; g.run(6); g.stop()
expect(g.me().inToday == 0 and g.me().suspicion == 0, "a home sold: no income, no suspicion (" .. g.me().suspicion .. ")")
g = game(g.saved, with({sales = 7, watch = 3})); g.run(5); g.on.untaxed("untaxed", {amount = 50000}); g.run(40); g.bank = g.bank + 50000; g.run(6); g.stop()
expect(g.me().inToday == 50000 and g.me().suspicion > 0, "money that comes much later counts as ever")
for _, bad in ipairs({5, {}, {amount = "x"}, {amount = 1 / 0}, {amount = 9e9}}) do expect(pcall(g.on.untaxed, "untaxed", bad), "nonsense changes nothing") end
local said; g.run(4); for _, e in ipairs(g.events) do if e[1] == "economy" then said = e[2] end end
expect(math.type(said.score) == "integer" and said.broke == false, "the others hear the credit score: " .. tostring(said.score))
-- fees
g = game(nil, with({fees = true})); g.bank = 500; g.run(3); g.cash, g.bank = g.cash + 100, g.bank - 100; g.run(5); expect(g.cash == 1097, "the machine takes $3")
for _ = 1, 7 do g.day() end; g.run(10); expect(g.cash == 1085, "an account fee of $12 a week: " .. g.cash)
-- investments (the same dice each time)
math.randomseed(4)
g = game(nil, FREE); g.choice["How much"](2); g.action["Pay in from my wallet"](); g.run(5); expect(g.cash == 500 and g.me().put.savings == 500, "$500 saved")
g.day(); expect(g.me().put.savings == 501, "0.2 % a day"); expect(g.me().inToday == 0 and g.me().outToday == 0, "neither spent nor earned")
g.action["Pay out to my wallet"](); g.run(5); expect(g.cash == 1000 and g.me().put.savings == 1, "and back")
g.choice["Where"](3); g.action["Pay in from my wallet"](); g.run(5)
local low, high = 1e9, 0; for _ = 1, 300 do g.day(); local v = g.me().put.shares; low, high = math.min(low, v), math.max(high, v) end
expect(low < 500 and high > 500 and low > 0, string.format("shares go up and down: %d to %d", low // 1, high // 1))
-- the freeze takes the money out of the game's account and pays it back
local TESTROW = "Test: freeze the account"
g = game(nil, with({seize = true, sales = 7, tax = 10})); g.bank = 80000; g.run(4); g.action[TESTROW](); g.run(6)
expect(g.bank == 1 and g.me().held == 79999, "frozen: the account is empty, the money is held")
expect(g.me().outToday == 0 and g.open() == 0, "taking it is neither spending nor taxed")
g.bank = g.bank + 500; g.run(6); expect(g.bank == 1 and g.me().held == 80499, "what you pay in meanwhile is held too")
g.day(); g.day(); expect(g.bank == 1, "two days: still frozen"); g.day(); g.run(6)
expect(g.bank == 80500 and g.me().held == 0 and g.me().inToday == 0, "three days: every dollar is back, no income tax on it")
g.bank = 1; g.run(4); g.action["Pay the last held money back again"](); g.run(6); expect(g.bank == 80500, "after an old save: paid back again")
g.action["Pay the last held money back again"](); g.run(6); expect(g.bank == 80500, "but not twice")
g.action[TESTROW](); g.run(6); g.bank = 80500; g.on.player_spawned(); g.run(12); expect(g.bank == 1 and g.me().held == 80499, "a save from before the freeze does not double the money")
g.action["End the investigation now"](); g.run(6); expect(g.bank == 80500 and g.me().held == 0, "ended by hand: all back")
g.action[TESTROW](); g.run(6); g.stop(); expect(g.bank == 1 and g.me().held == 80499, "ended half a minute after a new body: that may be a load, nothing is paid into its account")
expect(g.me().took == g.me().held, "what the freeze took is written down as taken (" .. tostring(g.me().took) .. ")")
-- money the bank owes for another reason (a refund, a sale that did not fit) was never taken out of the account: a new body and a wage in
-- the same moment do not make it "there again"
do
  local x = game({who_AB = {held = 300, took = 0, seen = 5000}}, with({})); x.bank = 6000; x.run(40)
  expect(x.bank == 6300 and x.me().held == 0, "owed by the bank, and the account is higher for another reason: paid all the same ($" .. x.bank .. ")")
  x = game({who_AB = {held = 800, took = 500, seen = 5000}}, with({})); x.bank = 5500; x.run(40)
  expect(x.bank == 5800 and x.me().held == 0 and x.me().took == 0, "a save from before the freeze: what was taken is there again, the rest is paid ($" .. x.bank .. ")")
  x = game({who_AB = {held = 300, seen = 5000}}, with({})); x.bank = 5300; x.run(40)     -- a store of 1.0.0 knows no "took": all of it, as it was
  expect(x.bank == 5300 and x.me().held == 0, "a store of 1.0.0: a save from before the freeze still doubles nothing ($" .. x.bank .. ")")
  x = game({who_AB = {held = 300, seen = 5000}}, with({})); x.bank = 5000; x.run(40)
  expect(x.bank == 5300 and x.me().held == 0, "a store of 1.0.0, the money is not there: paid back ($" .. x.bank .. ")")
end
g = game(g.saved, with({seize = true, sales = 7, tax = 10})); g.bank = 1; g.run(40); g.stop(); g.run(1); expect(g.bank == 80500 and g.me().held == 0, "mod switched off: all back")
g = game(nil, with({seize = true})); g.bank = 5000; g.refuse = true; g.run(4); g.action[TESTROW](); g.run(40); expect(g.bank == 5000 and g.me().held == 0, "refused by the game: nothing is counted as held")
g = game(nil, with({seize = false})); g.bank = 5000; g.run(4); g.action[TESTROW](); g.run(10); expect(g.bank == 5000, "switched off: the account is left alone")
-- the week
g = game(nil, with({life = 3, keep = 1000})); g.cash = 1000; for _ = 1, 7 do g.day() end
local seen = {}; for _, b in ipairs(g.me().bills) do seen[b.from] = b.left end
expect(seen["Landlord"] == 180, "rent once a week"); expect(seen["Leonida Power"] and seen["Leonida Power"] >= 28 and seen["City water"], "electricity and water")
g = game(nil, with({life = 3, keep = 1000})); for _ = 1, 7 do g.on.homes("homes", {value = 9000}); g.day() end
seen = {}; for _, b in ipairs(g.me().bills) do seen[b.from] = b.left end
expect(seen["Landlord"] == nil and seen["County"] == 90, "a home of your own: property tax instead of rent")
-- licence and car
g = game(nil, with({duty = true, keep = 1000})); g.car = 0x99; g.run(4)
local function papers() for i = #g.events, 1, -1 do if g.events[i][1] == "economy" then return g.events[i][2].papers end end end
expect(not papers().licence and not papers().registered and not papers().insured, "at first there are no papers")
g.action["Take the driving test ($48)"](); g.speed = 12; g.run(121); expect(g.me().licence, "two minutes of clean driving: passed")
g.action["Register this car ($85)"](); g.action["Car insurance: take out or cancel"](); g.run(4); expect(papers().licence and papers().registered and papers().insured, "all in order")
g.car = 0x98; g.run(4); expect(papers().licence and not papers().registered, "another car is not registered")
g.on.points("points", {points = 12}); g.run(4); expect(not papers().licence and g.me().suspended == 7, "twelve points: suspended")
for _ = 1, 7 do g.day() end; g.run(4); expect(papers().licence, "a week later you may drive again")
g = game(nil, with({duty = true, keep = 1000})); g.car = 0x99; g.run(4); g.action["Take the driving test ($48)"](); g.speed = 20; g.run(5); g.speed = 2; g.run(3); expect(not g.me().licence, "a crash fails the test")
g.driver = 9; g.run(1); local inCab = g.open(); g.on.wanted_changed("wanted_changed", {level = 1, was = 0}); expect(g.open() == inCab, "a passenger is not asked for papers"); g.driver = nil
g.run(1); local before = g.open(); g.on.wanted_changed("wanted_changed", {level = 1, was = 0}); expect(g.open() == before + 550, "caught without papers: $550")
g.on.wanted_changed("wanted_changed", {level = 1, was = 0}); expect(g.open() == before + 550, "once a day")
-- the bank looks at deposits
g = game(nil, with({watch = 2})); g.bank = 0; g.run(3); g.bank = 12000; g.run(4); expect(g.me().suspicion >= 40 and g.me().frozen == 0, "one large deposit: reported")
g.bank = 400000; g.run(4); expect(g.me().frozen == 3, "a huge one after it: investigated")
g.choice["How much"](1); g.action["Pay in from my wallet"](); g.run(3); expect(g.cash == 1000, "frozen: nothing goes in"); g.action["Take the loan"](); g.run(3); expect(g.cash == 1000, "and no loan")
for _ = 1, 3 do g.day() end; expect(g.me().frozen == 0, "three days later it is free"); g.action["Pay in from my wallet"](); g.run(3); expect(g.cash == 900, "and works again")
g = game(nil, with({watch = 2})); g.run(3); for _ = 1, 5 do g.bank = g.bank + 9000; g.run(4) end; expect(g.me().frozen == 3, "five times just under $10,000: seen through")
g = game(nil, with({watch = 2})); g.run(3); for _ = 1, 20 do g.bank = g.bank + 900; g.run(4) end; expect(g.me().suspicion == 0, "small wages bother nobody")
g = game(nil, with({card = true})); g.run(4); g.texts = {}; g.run(2); expect(#g.texts == 0, "card: not with the phone away")
g.phone = 0; g.run(2); expect(table.concat(g.texts, " "):find("Your money Wallet") ~= nil, "card: with the phone out")
g.shown.money = {x = .88, y = .02, w = .11, h = .05}; g.texts = {}; g.run(1); expect(table.concat(g.texts, " "):find("^Bills Open bills") ~= nil and not table.concat(g.texts, " "):find("Wallet"), "card: beside the menu's own money only the bills"); g.shown.money = nil
g.phone = -1; g.run(1); g.texts = {}; g.run(2); expect(#g.texts == 0, "card: gone with the phone")
-- the apps on the phone
g = game(nil, with({tax = 10, sales = 7})); g.bank = 20000; g.run(3)
local function every_page(when)
  for id in pairs(g.apps) do
    local seen = {[""] = true}
    local list = {""}
    while #list > 0 do
      local path = table.remove(list)
      local ok, p = pcall(g.page, id, path)
      expect(ok and p ~= nil, "app " .. id .. " " .. path .. " (" .. when .. ")" .. (ok and "" or ": " .. tostring(p)))
      for _, it in ipairs(ok and p or {}) do if type(it) == "table" and it.open and not seen[it.open] then seen[it.open] = true; list[#list + 1] = it.open end end
    end
  end
end
every_page("nothing yet")
g.press("bank", "bills", "Pay by themselves"); expect(g.me().auto == false, "bills no longer pay themselves")
g.on.bill("bill", {from = "Landlord", what = "rent", amount = 300}); g.on.bill("bill", {from = "Police", what = "speeding", amount = 150}); g.run(12)
expect(g.open() == 450 and g.cash == 1000 and g.badges.bank == 2, "they wait, with a number on the sign")
expect(#g.me().bills == 2 and g.page("bank", g.bill())[1].right == "$300", "a bill has its page")
g.press("bank", g.bill(), "Pay from the account"); g.run(8)
expect(g.open() == 150 and g.bank == 19700 and g.me().outToday == 0, "paid from the account: no spending, no sales tax (" .. g.bank .. ", out " .. g.me().outToday .. ")")
expect(g.cash == 1000, "and nothing from the wallet")
g.press("bank", g.bill(), "Pay from the wallet"); g.run(4); expect(g.open() == 0 and g.cash == 850, "or in cash")
g.on.bill("bill", {from = "A", what = "x", amount = 100}); g.on.bill("bill", {from = "B", what = "y", amount = 200}); g.press("bank", "bills", "Pay all"); g.run(8)
expect(g.open() == 0 and g.bank == 19400, "all of them at once")
g.on.bill("bill", {from = "A", what = "x", amount = 100}); g.refuse = true; g.press("bank", g.bill(), "Pay from the account"); g.run(20); g.refuse = false
expect(g.open() == 100 and g.bank == 19400, "the bank refuses: the bill stays")
local lost = g.held; g.press("bank", g.bill(), "Pay from the account"); g.held[1] = nil; g.run(20)
expect(g.open() == 100 and lost == g.held, "a transfer that never arrives pays nothing")
g.press("bank", g.bill(), "Pay from the account"); g.run(1); expect((g.press("bank", g.bill(), "Pay from the account") or ""):find("on its way"), "a second time says why not"); g.run(12)
expect(g.open() == 0 and g.bank == 19300, "and is taken once: " .. g.bank)
g.press("bank", "insurance", "Health insurance"); expect(g.me().insured == true, "insurance on the phone")
g.press("bank", "insurance", "Health insurance")
g.press("bank", "loan", "How much", -1); g.press("bank", "loan", "Take the loan"); g.run(4); expect(g.me().loan and g.me().loan.left == 500 and g.cash == 1350, "a loan of $500")
g.press("bank", "loan", "Pay it back"); g.run(4); expect(g.me().loan == nil and g.cash == 850, "and back")
expect((g.press("bank", "loan", "Declare bankruptcy") or ""):find("^off"), "no bankruptcy without debts")
-- deposits and shares
g.press("invest", "fund:savings", "From", 1); g.press("invest", "fund:savings", "Pay in"); g.run(8)
expect(g.me().put.savings == 1000 and g.bank == 18300 and g.cash == 850, "savings from the account")
g.press("invest", "fund:savings", "Pay out"); g.run(8); expect(g.me().put.savings == 0 and g.bank == 19300, "and back to it")
g.press("invest", "terms", "Pay in"); g.run(8); expect(#g.me().terms == 1 and g.bank == 18300, "a fixed deposit")
g.day(); g.day(); expect(#g.me().terms == 1, "locked"); g.day()
expect(#g.me().terms == 0 and math.abs(g.me().put.savings - 1000 * 1.004 ^ 3) < 5, "ready after three days: " .. g.me().put.savings)
local savings = g.me().put.savings
g.press("invest", "terms", "Pay in"); g.run(8); g.press("invest", "terms", "$1,000"); expect(#g.me().terms == 0 and g.me().put.savings == savings + 1000, "early: without the interest")
local before = g.bank
g.press("invest", "stock:tech", "Buy"); g.run(8); expect(g.bank == before - 1000 and g.me().stock.tech.count > 0, "shares bought")
every_page("with everything")
local low, high = 1e9, 0
for _ = 1, 60 do g.day(); local p = g.saved.market.tech.price; low, high = math.min(low, p), math.max(high, p) end
expect(low > 0.8 and high < 110 and high > low * 1.05, string.format("the price moves: %.2f to %.2f", low, high))
expect(#g.saved.market.tech.hist == 48, "the chart has an end")
g.on.bill("bill", {from = "A", what = "x", amount = 100}); before = g.cash; g.press("invest", "stock:rail", "Buy"); g.run(6); expect(g.me().stock.rail == nil, "no shares with open bills")
g.press("bank", "bills", "Pay all"); g.run(10)
local worth = g.me().stock.tech.count * g.saved.market.tech.price
before = g.bank; g.press("invest", "stock:tech", "Sell half"); g.run(8); expect(math.abs(g.bank - before - worth / 2) < 2, "half sold for " .. g.bank - before)
g.refuse = true; local count = g.me().stock.tech.count; g.press("invest", "stock:tech", "Sell all"); g.refuse = false
expect(g.me().stock.tech and math.abs(g.me().stock.tech.count - count) < 1e-9, "a sale the bank refuses is undone")
g.press("invest", "stock:tech", "Sell all"); g.run(8); expect(g.me().stock.tech == nil, "all sold")
expect(#g.me().taxed <= 14, "taxes of two weeks")
local copy = game(g.saved, FREE); expect(copy.me().auto == false and copy.saved.market.tech.price > 0, "kept over a restart")
-- what the review of 2026-12-22 found: nothing is paid twice, lost or booked for more than came through
local function rich(set) local x = game(nil, with(set or {}), 1000); x.bank = 20000; x.run(2); return x end
for wait = 0, 9 do                                -- the automatic payment must not pay a bill that a transfer is paying
  local x = rich(); x.run(wait); x.on.bill("bill", {from = "A", what = "x", amount = 300}); if x.open() > 0 then
    x.press("bank", x.bill(), "Pay from the account"); local left = x.press("bank", x.bill(), "Pay from the wallet"); x.run(20)
    expect(x.open() == 0 and x.bank + x.cash == 20700, "paid once, whenever the automatic payment comes (" .. wait .. "): " .. x.bank + x.cash)
    expect(type(left) == "string" and left:find("on its way"), "the wallet waits")
  end
end
g = rich(); g.press("bank", "bills", "Pay by themselves")
g.on.bill("bill", {from = "A", what = "x", amount = 300}); g.press("bank", g.bill(), "Pay from the account"); g.on.player_spawned(); g.run(20)
expect(g.open() == 0 and g.bank == 19700, "you die while it is on its way: the bill is paid")
g.on.bill("bill", {from = "A", what = "x", amount = 300}); g.press("bank", g.bill(), "Pay from the account"); g.stop()
do local held = g.held; local x = game(g.saved, with({})); x.bank, x.cash = g.bank, g.cash; x.held = {}; x.bank = x.bank - 300; x.run(20); expect(x.open() == 0 and x.bank == 19400, "switched off and on again: it still counts"); held[1] = nil end
g = rich(); g.press("invest", "fund:savings", "From", 1); g.press("invest", "fund:savings", "Pay in"); g.model = 0xCD; g.run(20)
expect((g.me() or {put = {savings = 0}}).put.savings == 0, "another character gets none of it"); g.model = 0xAB; g.bank = 19000; g.run(20); expect(g.me().put.savings == 1000, "and it is there when you are back")
g = rich(); g.press("bank", "bills", "Pay by themselves"); g.on.bill("bill", {from = "A", what = "x", amount = 5000}); g.press("bank", g.bill(), "Pay from the account"); g.held[1] = -40; g.run(20)
expect(g.open() == 4960 and g.bank == 19960 and g.me().inToday == 0, "only what really came through is paid: " .. g.open() .. " open")
g = rich(); g.press("invest", "fund:savings", "From", 1); g.press("invest", "stock:tech", "Buy"); g.run(8); g.clock = g.clock + 60; g.run(2)
g.me().stock.tech.count = 9000000 / g.saved.market.tech.price; local many = g.me().stock.tech.count
g.press("invest", "stock:tech", "Sell all"); g.run(8); expect(math.abs(g.me().stock.tech.count / many - 7 / 9) < 0.01, "two million at a time, the rest stays yours")
local rest = g.me().stock.tech.count; g.press("invest", "stock:tech", "Sell all"); g.held[1] = 500000; g.run(8)
expect(math.abs(g.me().stock.tech.count - (rest - many * 2 / 9 + many * 1.5 / 9)) < many * 0.01, "a quarter arrives: the shares for the rest are back")
g = rich(); g.press("bank", "bills", "Pay by themselves")
g.on.bill("bill", {from = "A", what = "x", amount = 100}); g.on.bill("bill", {from = "B", what = "y", amount = 700})
local first = g.bill(); local old = g.item("bank", first, "Pay from the wallet"); g.press("bank", first, "Pay from the wallet"); g.run(3)
expect(g.item("bank", first, "This bill is paid") ~= nil, "the page of a paid bill never becomes the next one"); expect(pcall(old.on) and g.open() == 700, "and its old button pays nothing")
local all = g.item("bank", "bills", "Pay all"); g.on.bill("bill", {from = "C", what = "z", amount = 50}); all.on(); g.run(8)
expect(g.open() == 50 and g.bank == 19300, "a new bill since the question: only what was shown is paid"); expect(all.confirm and g.item("bank", g.bill(), "Pay from the account").confirm ~= nil, "both ask first")
-- licences
g = game(nil, with({duty = true})); g.run(2)
expect((g.press("papers", "licence:car", "Take the test") or ""):find("Sit in a car"), "a test needs a car")
g.car = 77; g.speed = 12; g.press("papers", "licence:car", "Take the test"); g.run(60); every_page("in the test"); g.run(70)
expect(g.me().licence == true and g.me().since.car == 0, "passed: the licence is there")
expect(g.page("papers", "licence:car")[2].kind == "card" or g.page("papers", "licence:car")[1].kind == "card", "as a card")
expect(g.page("papers", "licence:car")[1].right == "valid", "and valid")
local mails = 0; for _, e in ipairs(g.events) do if e[1] == "mail" then mails = mails + 1; expect(type(e[2].sender) == "string" and type(e[2].subject) == "string" and type(e[2].text) == "string", "a letter: " .. tostring(e[2].sender) .. " / " .. tostring(e[2].subject)) end end
expect(mails >= 2, "letters came: " .. mails)
local function says() for i = #g.events, 1, -1 do if g.events[i][1] == "economy" then return g.events[i][2].papers end end end
expect(says().licence == true and says().gun == false, "the police hear of the licence and of no gun permit")
g.press("papers", "licence:gun", "Apply"); g.run(12); g.day(); g.run(4)
expect(g.me().since.gun == 1 and says().gun == true, "the permit comes a day later")
expect((g.press("papers", "licence:boat", "Take the test") or ""):find("no boat"), "the boat test wants a boat")
g.press("papers", "licence:pilot", "Take the test"); g.run(190); expect(g.me().since.pilot == nil, "on the ground nobody learns to fly")
g.press("papers", "cars", "Register this car"); expect(next(g.me().cars) ~= nil, "registered on the phone"); every_page("with papers")
g.on.points("points", {points = 12}); expect(g.me().suspended > 0 and g.page("papers", "licence:car")[1].tone == "bad", "suspended: the card says so")
g.on.web_ask("web_ask"); expect(g.events[#g.events][1] == "web_site", "the office has a page in the browser")
g.on.web_do("web_do", {from = "economy", act = "boat"}); expect(g.opened and g.opened[2] == "licence:boat", "which leads to the app")
for l, fn in pairs(g.status) do local ok, v = pcall(fn); expect(ok, l .. ": " .. tostring(v)) end
g.action["Test: a day passes"](); g.stop()
-- forged papers (Backroom gives them, Police Supremacy finds them out)
g = game(nil, with({duty = true})); g.run(4)
local function shows() for i = #g.events, 1, -1 do if g.events[i][1] == "economy" then return g.events[i][2].papers end end end
g.on.forged("forged", {what = "car"}); g.run(4)
expect(g.me().licence == true and shows().licence == true and shows().forged == true, "forged: the police see a licence, and that it is none")
expect(g.page("papers", "licence:car")[1].right == "valid" and g.item("papers", "licence:car", "forged").tone == "quiet", "forged: valid on the card, small print on its own page")
expect(g.item("papers", "", "forged") == nil and g.item("papers", "", "About this paper").open == "licence:car", "forged: the list says nothing, and leads to its page")
g.on.points("points", {points = 5}); expect(g.me().points == 5, "forged: points count"); g.on.points_gone("points_gone", {points = 6}); expect(g.me().points == 0, "points gone, never below nothing")
g.on.points("points", {points = 7}); g.on.points_gone("points_gone", {points = 6}); expect(g.me().points == 1, "six points less")
local kept = game(g.saved, with({duty = true})); expect(kept.me().fake.car == true, "forged: kept over a restart")
g.car = 77; g.speed = 12; g.press("papers", "licence:car", "Take the test"); g.run(130); expect(g.me().licence and not g.me().fake.car and shows().forged == false, "forged: the real test makes it a real one")
g.on.forged("forged", {what = "car"}); expect(not g.me().fake.car, "forged: a real licence is not replaced")
g.on.forged_found("forged_found", {what = "car"}); expect(g.me().licence == true, "found out: a real one stays")
g = game(nil, with({duty = true})); g.on.forged("forged", {what = "car"}); g.on.forged("forged", {what = "gun"}); g.run(4)
expect(shows().gun == true and shows().forged_gun == true, "forged: a gun permit")
g.on.forged_found("forged_found", {what = "gun"}); g.run(4); expect(shows().gun == false and shows().licence == true, "found out: the permit is gone, the licence is not looked at")
g.on.forged_found("forged_found", {what = "car"}); g.run(4); expect(shows().licence == false and g.me().since.car == nil, "found out: the licence is gone")
g.on.forged("forged", {what = "gun"}); g.press("papers", "licence:gun", "Apply"); g.run(12); g.day(); g.run(4); expect(g.me().since.gun and not g.me().fake.gun, "forged: the real permit can still be had")
for _, bad in ipairs({5, "x", {}, {what = 5}, {what = "boat"}, {points = "a"}}) do g.on.forged("forged", bad); g.on.forged_found("forged_found", bad); g.on.points_gone("points_gone", bad) end; expect(true, "nonsense in these events breaks nothing")
g = game(nil, with({duty = false})); g.on.forged("forged", {what = "car"}); g.run(4); expect(shows().forged == false, "papers switched off: nobody looks for forged ones")
-- documents: every contract as a paper, with the figures the part really works with
local function docs(from)                         -- id -> paper, as the phone gets them
  local out, list = {}, nil
  local at = #g.events
  g.on.docs_ask("docs_ask", {})
  for i = at + 1, #g.events do if g.events[i][1] == "docs" and g.events[i][2].from == (from or "economy") then list = g.events[i][2].list end end
  for _, d in ipairs(assert(list, "no documents")) do assert(not out[d.id], "twice: " .. d.id); out[d.id] = d end
  return out, #list
end
local function field(d, name) for _, f in ipairs(d.items[1].fields) do if f[1] == name then return f[2] end end end
local function has(d, text) for _, i in ipairs(d.items) do if i.text:find(text, 1, true) then return i end end end
local function letters(path) local c = 0; for _, e in ipairs(g.events) do if e[1] == "mail" and e[2].path == path then c = c + 1; expect(e[2].app == "phone.docs", "the letter leads to " .. path) end end return c end
g = game(nil, FREE); g.on.docs_ask("docs_ask", {}); g.run(40); local d, count = docs()
expect(count == 1 and d.account and field(d.account, "Credit score") == "600", "documents: nothing agreed, only the account's terms (" .. count .. ")")
g = game(nil, with({life = 3, keep = 1000, interest = 2})); g.run(20); expect(docs().lease == nil and letters("d:economy|lease") == 0, "documents: no lease before Home could speak")
g.run(20); d = docs()
expect(d.lease and field(d.lease, "Rent") == "$180 a week" and letters("d:economy|lease") == 1, "documents: a rental contract with a letter, $180 a week")
expect(has(d.lease, "$15 on top, then 2 % more each day"), "documents: the late fee is the one that is charged: " .. d.lease.items[3].text)
for k = 1, 6 do expect(field(docs().lease, "Next rent") == "in " .. 8 - k .. " days", "documents: next rent " .. field(docs().lease, "Next rent")); g.day() end
expect(field(docs().lease, "Next rent") == "tomorrow", "documents: tomorrow"); g.day()
local function billed(from) local s = 0; for _, b in ipairs(g.me().bills) do if b.from == from then s = s + b.left end end return s end
expect(billed("Landlord") == 180, "documents: and it came on that day")
local copy = game(g.saved, with({life = 3, keep = 1000})); g, copy = copy, g; g.run(40); expect(letters("d:economy|lease") == 0 and field(docs().lease, "Since") == "day 0", "documents: no second letter after a restart")
expect(docs().power and docs().water, "documents: electricity and water")
g.on.doc_do("doc_do", {from = "economy", id = "lease", act = "end"}); d = docs()
expect(not d.lease and not d.power and not d.water and d.flat, "documents: notice given, and what belonged to the flat is gone")
g.me().bills = {}; for _ = 1, 14 do g.day() end
expect(g.me().noflat and billed("Landlord") + billed("Leonida Power") + billed("City water") == 0 and billed("Living costs") > 0, "documents: two weeks without rent, electricity and water")
g.on.doc_do("doc_do", {from = "economy", id = "flat", act = "rent"}); expect(docs().lease and docs().power and not docs().flat, "documents: a flat again")
for _ = 1, 2 do g.on.homes("homes", {value = 9000}); g.run(4) end; d = docs(); expect(not d.lease and field(d.property, "Tax") == "$90 a week", "documents: a home of your own ends it, 1 % property tax")
-- insurance, loan, deposit, tax
g = game(nil, with({tax = 10})); g.run(2); g.bank = 20000; g.dark = true; g.run(1); g.dark = false; g.run(3)
g.press("bank", "insurance", "Health insurance"); d = docs(); expect(field(d.health, "Premium") == "$30 a day" and field(d.health, "We pay") == "80 %" and letters("d:economy|health") == 1, "documents: health insurance, $30 a day, 80 %")
g.on.doc_do("doc_do", {from = "economy", id = "health", act = "end"}); expect(not g.me().insured and not docs().health, "documents: ended there, ended here")
g.press("bank", "loan", "Take the loan"); g.run(3); d = docs().loan; expect(d and field(d, "Borrowed") == "$1,000" and field(d, "Still open") == "$1,000" and letters("d:economy|loan") == 1, "documents: the loan agreement")
local next_ = field(d, "Next instalment"); g.press("bank", "bills", "Pay by themselves"); g.day()
local came; for _, b in ipairs(g.me().bills) do if b.what:find("instalment") or b.from == "Bank" then came = "$" .. b.left end end
expect(came == next_, "documents: the instalment it names is the one that comes: " .. next_ .. ", " .. tostring(came))
g.cash = 5000; g.run(2); g.press("bank", "bills", "Pay all"); g.run(12); g.press("invest", "terms", "Pay in"); g.run(8); d = docs(); expect(d.term1 and field(d.term1, "Paid in") == "$1,000" and letters("d:economy|term1") == 1, "documents: a fixed deposit")
g.press("invest", "terms", "$1,000"); expect(not docs().term1, "documents: gone with the deposit")
g.cash = g.cash + 1000; g.run(3); g.day(); d = nil; for id, x in pairs((docs())) do if id:find("^tax") and (not d or tonumber(id:sub(4)) > tonumber(d.id:sub(4))) then d = x end end
local made = g.me().assessed[1]; expect(d and field(d, "Tax") == "$" .. made.tax and made.tax == math.floor(made.income / 10 + .5) and d.items[1].right == "open", "documents: a tax assessment, open: " .. (d and d.sub or "none"))
g.press("bank", "bills", "Pay all"); g.run(12); expect(docs()[d.id].items[1].right == "settled", "documents: paid, settled")
for _ = 1, 6 do g.cash = g.cash + 1000; g.run(3); g.day() end; local taxes = 0; for id in pairs((docs())) do if id:find("^tax") then taxes = taxes + 1 end end; expect(taxes == 3, "documents: the last three assessments")
-- cars
g.car = 0x99; g.press("papers", "cars", "Register this car"); g.run(2); d = docs("economy.cars")
expect(d["car:99"] and d["car:99"].items[1].right == "not insured" and letters("d:economy.cars|car:99") == 1, "documents: a registration for the car")
g.press("bank", "insurance", "Car insurance"); expect(docs("economy.cars")["car:99"].items[1].right == "insured" and field(docs().carins, "Premium") == "$40 a week", "documents: insured, $40 a week")
g.me().licence = true; g.on.points("points", {points = 4}); expect(field(docs().carins, "Premium") == "$48 a week", "documents: four points, 20 % more")
g.on.doc_do("doc_do", {from = "economy.cars", id = "car:99", act = "off"}); expect(next(g.me().cars) == nil and next((docs("economy.cars"))) == nil, "documents: taken off the register")
g.on.doc_do("doc_do", {from = "economy", id = "carins", act = "end"}); expect(not g.me().carInsured, "documents: car insurance ended")
for _, bad in ipairs({5, {}, {from = "economy"}, {from = "economy", id = 5, act = {}}, {from = "economy.cars", id = "car:none", act = "off"}, {from = "home", id = "lease", act = "end"}}) do expect(pcall(g.on.doc_do, "doc_do", bad), "documents: nonsense does nothing") end
-- as much as there can be fits into one event (32 KiB)
local function size(v) if type(v) == "table" then local s = 2; for k, x in pairs(v) do s = s + #tostring(k) + 4 + size(x) end return s end return #tostring(v) + 3 end
for i = 1, 20 do g.me().cars[string.format("%08X", i)] = ("Long name of a car"):rep(2) end
local most = 0; g.on.docs_ask("docs_ask", {}); for i = #g.events - 1, #g.events do most = math.max(most, size(g.events[i][2])) end
expect(most < 32000, "documents: twenty cars fit into one event (" .. most .. " bytes)")
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("economy_test failed") end
