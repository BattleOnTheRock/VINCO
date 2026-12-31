-- Test of Economy & money balancer (docs/mod-tests.md): what a day and a week cost, taxes, bills, loan, investments, the freeze, car and
-- licence, and the apps on the phone. The money is the test's purse; the clock, the car, its speed and the police are stand-ins,
-- so is the luck. On the phone a button is pressed as the player does it: a grey one can't be, a question is answered.
-- As if nobody had come for a long time and no trouble was near: what the shared gap (stage.lua) keeps.
local function long_ago(chunk)
  for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, chunk or "=stage") end
  T.set("turns", {}, chunk or "=stage")
end
local cfg = T.need("cfg")
local PHONE = "_UNNAMED::_0xA0567FFC02A30D36"
local w = {}                                                 -- minute (of the month), car, ms, wanted, stolen, phone, dark, dead, frames (the account book of the menu writes between two of them)

local function my() return T.need("my") end
local function mods() return T.need("_ENV").vh end
local function mine() return string.format("who_%X", mods().model_key(vh.native("PLAYER::PLAYER_PED_ID")) or 0) end
local function load(saved)                                   -- as at the start of a game, from what was saved
  T.set("who", nil) T.set("my", nil) T.set("moving", nil) mods().store.set(mine(), saved)
  T.need("load")(vh.native("PLAYER::PLAYER_PED_ID"))
  return my()
end
local function fresh() return load(nil) end                  -- the money matters of somebody new
local function tick(n)                                       -- the mod looks once a second: at once, the last time by itself
  for _ = 2, n or 1 do if w.frames then T.set("nextTick", 0) T.wait(20) else T.need("look")(vh.ticks()) end end
  T.set("nextTick", 0) T.wait(20)
end
local function see() tick(3) end                             -- what stands still for a second counts
local function owe() return T.need("owe")() end
local function wipe() my().bills = {} end
local function luck(v)
  local was = math.random
  math.random = function(a, b) return not a and v or b and a or 1 end
  T.later(function() math.random = was end)
end
local function manual() T.set("nextCollect", vh.ticks() + 10 ^ 9) end                     -- bills are not collected by themselves
local function clear()
  fresh() T.set("minutes", 0) T.set("lastClock", nil) T.set("seenCash", nil) T.set("seenBank", nil) T.set("readCash", nil) T.set("readBank", nil)
  local moved = T.need("moved", "=ledger")        -- booked under another name and never seen: on 2026-12-25 something was left in the game, and took the money of a later case
  for i = #moved, 1, -1 do vh.log(string.format("economy: test: left over: %s booked %d, %.1f s ago", moved[i].mod, moved[i].sum, (vh.ticks() + 60000 - moved[i].till) / 1000)) moved[i] = nil end
  local bought = T.need("receipts").list for i = #bought, 1, -1 do bought[i] = nil end      -- the clock of the next case may stand earlier: no question about what this one bought
  T.set("ours", 0) T.set("nextMove", 0) T.set("fresh", false) T.set("test", nil) T.set("homesAt", -99999) T.set("policeAt", -99999) T.set("papersFine", -1)
end
local function start(wallet, bank)                           -- nothing open, noon of the tenth, on foot
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  w = {minute = 10 * 1440 + 720, ms = 0, wanted = 0, phone = -1}
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.minute // 1440 end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.minute % 1440 // 60 end)
  T.fake("CLOCK::GET_CLOCK_MINUTES", function() return w.minute % 60 end)
  T.fake("CLOCK::GET_CLOCK_MONTH", function() return w.month or 0 end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function() return w.dead or false end)
  T.fake("STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS", false)
  T.fake("CAM::IS_SCREEN_FADED_OUT", function() return w.dark or false end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car and ped or nil end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return not w.cab and ped or nil end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.ms end)
  T.fake("VEHICLE::IS_VEHICLE_STOLEN", function() return w.stolen or false end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.wanted end)
  T.fake("VEHICLE::IS_THIS_MODEL_A_BOAT", function() return w.boat or false end)
  T.fake("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", function() return w.high or 0 end)
  T.fake(PHONE, function() return w.phone end)
  T.fakeVh("model_name", function() return "Test car" end)
  T.keep(cfg) T.keep(T.need("market"))
  T.toggle("Dearer the richer I am", false)
  T.choose("Money balance", "As before") T.toggle("Driving test with rules", false) T.toggle("A debt collector comes in person", false)
  T.toggle("Income tax in bands", false) T.toggle("The tax office asks questions", false) T.toggle("Debts are collected in steps", false) T.choose("How your income is taxed", "Once a day")      -- these have cases of their own
  clear() manual()
  T.later(function() clear() T.set("nextCollect", 0) end)
  T.purse(wallet or 5000, bank or 50000)
  luck(.4)                                                   -- electricity: its middle price
  see()
end
local function lived(seconds) T.set("lived", seconds or 2400, "=more") end               -- how long was played since the last accounting
local function day(n) for _ = 1, n or 1 do lived() T.press("Test: a day passes") end end
local function from(who)                                     -- what is open there
  local sum = 0
  for _, b in ipairs(my().bills) do if b.from == who then sum = sum + b.left end end
  return sum
end

-- the phone: a row by the beginning of its text; press it as the player does
local function item(app, path, text)
  for _, i in ipairs((T.phone(app, path))) do if type(i) == "table" and tostring(i.text):sub(1, #text) == text then return i end end
  error("no \"" .. text .. "\" on " .. app .. " /" .. path, 2)
end
local function tap(app, path, text, answer)                  -- answer: "no" to its question, else yes -> the question
  local i = item(app, path, text)
  if i.why then error("\"" .. text .. "\" is grey: " .. i.why, 2) end
  if answer ~= "no" then i.on(0) end
  return i.confirm
end
local function dial(app, path, text, want)                   -- a step, to the right until it shows it; back again after the case
  local was = item(app, path, text).right
  for _ = 1, 20 do if item(app, path, text).right == want then break end item(app, path, text).on(1) end
  if item(app, path, text).right ~= want then error("\"" .. text .. "\" never shows " .. want, 2) end
  T.later(function() for _ = 1, 20 do if item(app, path, text).right == was then return end item(app, path, text).on(1) end end)
end
local function grey(what, app, path, text, why) local i = item(app, path, text) T.ok(what, i.why == why, i.why or "not grey") end
local function bank() return select(2, T.purse()) end
local function oldest() return "bill:" .. my().bills[1].id end                            -- the page of the oldest bill
local function late() T.set("sentTill", 0) if T.need("moving") then T.need("moving").till = 0 end end            -- it has been on its way for 15 seconds
local function copy(t) if type(t) ~= "table" then return t end local c = {} for k, v in pairs(t) do c[k] = copy(v) end return c end
local function crash()                                       -- the game is gone at once: only what was saved is left
  load(copy(mods().store.get(mine(), nil)))
  T.set("fresh", true) T.set("nextMove", 0) manual()
end
local function respawn() w.dead = false T.emit("player_spawned", {}) T.wait(100) end
local function slow()                                        -- the account moves when the test says so -> arrive(only so much), all on its way
  local way = {}
  local function book(sign) return function(a)
    if way.fast then T.purse((T.purse()), bank() + sign * a) else way[#way + 1] = sign * a end
    return true, "Bank: moved"
  end end
  T.fakeVh("bank_take", book(-1)) T.fakeVh("bank_add", book(1))
  return function(part)
    local v = table.remove(way, 1) or 0
    T.purse((T.purse()), bank() + (part and (v < 0 and -part or part) or v))
  end, way
end
local function letter(words) local n, m = T.sent("mail") return n > 0 and tostring(m.subject):find(words, 1, true) ~= nil, n > 0 and m.sender .. ": " .. m.subject or "no letter" end

T.case("the five ways to live", function()
  start()
  for _, l in ipairs({{"Nothing", 0, 0, 0, 0}, {"Drifter", 20, 0, 0, 0}, {"Modest", 25, 180, 35, 15}, {"Comfortable", 60, 650, 90, 35}, {"Luxury", 200, 2400, 300, 120}}) do
    T.choose("Lifestyle", l[1])
    fresh()
    local sum = {food = 0, rent = 0, power = 0, water = 0, all = 0}
    for _ = 1, 7 do
      day()
      sum.food, sum.rent, sum.power, sum.water, sum.all = sum.food + from("Living costs"), sum.rent + from("Landlord"), sum.power + from("Leonida Power"), sum.water + from("City water"), sum.all + owe()
      wipe()
    end
    T.ok(l[1] .. ": $" .. l[2] .. " a day, $" .. l[3] .. " rent a week", sum.food == 7 * l[2] and sum.rent == l[3], "$" .. sum.food .. " in seven days, rent $" .. sum.rent)
    T.ok(l[1] .. ": electricity and water once a week, nothing else", sum.power == l[4] and math.abs(sum.water - l[5]) <= l[5] * .1 and sum.all == sum.food + sum.rent + sum.power + sum.water, "$" .. sum.power .. " and $" .. sum.water)
  end
  fresh() T.choose("Lifestyle", "Comfortable")
  T.emit("homes", {value = 9000}) T.wait(100)
  day(7)
  T.ok("with a home of your own: 1 % property tax instead of rent", from("Landlord") == 0 and from("County") == 90, "rent $" .. from("Landlord") .. ", tax $" .. from("County"))
end)

T.case("what everything costs", function()
  start(5000, 5000)
  local function food() wipe() day() return from("Living costs") end
  T.choose("Lifestyle", "Drifter")
  T.ok("the price level 100 %: $20", food() == 20, "$" .. from("Living costs"))
  T.slide("Price level", 200) T.ok("200 %: $40", food() == 40, "$" .. from("Living costs"))
  T.slide("Price level", 25) T.ok("25 %: $5", food() == 5, "$" .. from("Living costs"))
  T.slide("Price level", 100) T.toggle("Dearer the richer I am", true)
  T.ok("with $10,000 half as much again", food() == 30, "$" .. from("Living costs"))
  T.purse(5000, 95000) T.ok("with $100,000 twice", food() == 40, "$" .. from("Living costs"))
  T.purse(5000, 100000000) T.ok("at most three times", food() == 60, "$" .. from("Living costs"))
  T.purse(500, 400) T.ok("with next to nothing: the plain price", food() == 20, "$" .. from("Living costs"))
  T.purse(5000, 0) my().put.savings = 5000 T.ok("investments are money too", food() == 30, "$" .. from("Living costs"))
end)

T.case("taxes and bank fees", function()
  start()
  T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 7) T.slide("Income tax", 10) T.toggle("Bank fees", true)
  T.mark() T.purse(4900) see()
  T.ok("$100 spent: $7 sales tax on top", T.purse() == 4893 and T.told("sales tax, 7 % of $100: $7"), "$" .. T.purse())
  see() T.ok("the tax itself is not taxed", T.purse() == 4893 and my().outToday == 100, "out today $" .. my().outToday)
  T.purse(4883) see() T.ok("$10 spent: 70 cents, not yet a dollar", T.purse() == 4883, "$" .. T.purse())
  T.purse(4873) see() T.ok("the next $10 make it one", T.purse() == 4872, "$" .. T.purse())
  T.purse(0) see() T.ok("no cash left for the tax: a bill", from("Leonida tax office") == 341, "$" .. from("Leonida tax office") .. " for $4872")
  local TX = T.need("TAXES") T.emit("town_rule", {id = "tax", till = TX.day() + 3}) T.wait(60) T.ok("the town meeting: two points less", TX.rate() == 5, TX.rate()) T.emit("town_rule", {}) T.wait(60) T.ok("and over", TX.rate() == 7)
  wipe() T.slide("Sales tax", 0) T.purse(1000) see() T.purse(500) see()
  T.ok("0 %: no tax", T.purse() == 500 and owe() == 0, "$" .. T.purse())
  my().inToday = 0 T.purse(1500) see()
  T.ok("$1,000 earned", my().inToday == 1000 and T.says("Today"):find("in $1000", 1, true) == 1, T.says("Today"))
  day() T.ok("10 % income tax the next day", owe() == 100 and from("Leonida tax office") == 100, "$" .. owe())
  wipe() T.mark() T.purse(2000, select(2, T.purse()) - 500) see()
  T.ok("$500 out of a machine: no income, $3 fee", my().inToday == 0 and T.purse() == 1997 and T.told("cash machine fee: $3"), "$" .. T.purse())
  wipe() T.purse(1000) see() T.mark() local before = my().inToday T.emit("untaxed", {from = "city-services", amount = 3, what = "a ticket, money back"}) T.wait(60) T.purse(1003) see() see()
  T.ok("a fare given back into the wallet: no machine, no fee, no income", T.purse() == 1003 and not T.told("cash machine fee") and my().inToday == before, "$" .. T.purse() .. ", in today $" .. before .. " and $" .. my().inToday .. ", fee told " .. tostring(T.told("cash machine fee")))
  T.mark() T.emit("untaxed", {from = "city-services", amount = 50, what = "money back"}) T.purse(1053, select(2, T.purse()) + 0) see() see()
  T.purse(1553, select(2, T.purse()) - 500) see()
  T.ok("and a real machine after it still has its fee", T.purse() == 1550 and T.told("cash machine fee: $3"), "$" .. T.purse())
  wipe() T.purse(1000) see() T.mark() before = my().inToday local went = my().outToday
  T.emit("untaxed", {amount = 400}) T.wait(60) T.purse(1400) see() T.emit("untaxed", {amount = -400}) T.wait(60) T.purse(1400, select(2, T.purse()) - 400) see()
  T.ok("from the account into the wallet in two halves, told as no trade: no sales tax, no fee, no income", T.purse() == 1400 and my().inToday == before and my().outToday == went and not T.told("sales tax") and not T.told("cash machine fee"), "$" .. T.purse() .. ", in " .. my().inToday .. ", out " .. my().outToday)
  local function gone(sum, why) T.emit("ledger_new", {id = 1, mod = "taxi", pot = "cash", sum = sum, why = why or "did not go through"}) T.wait(60) end
  T.slide("Sales tax", 7) wipe() T.purse(1000) see() T.mark() before, went = my().inToday, my().outToday T.purse(1300) see() gone(-300) T.purse(1000) see()
  T.ok("a wage that was given up: no sales tax, no income", T.purse() == 1000 and my().inToday <= before and my().outToday == went and not T.told("sales tax"), "$" .. T.purse() .. ", in $" .. before .. " and $" .. my().inToday)
  gone(-300) T.purse(900) see()
  T.ok("something else bought right after it is taxed", T.purse() < 900 and T.told("sales tax"), "$" .. T.purse())
  T.slide("Sales tax", 0) my().cents = 0 T.purse(1553) see()
  T.toggle("Bank fees", false) T.purse(2497, select(2, T.purse()) - 500) see()
  T.ok("fees off: none", T.purse() == 2497, "$" .. T.purse())
  T.purse(100, 1499) see() my().days = 6 T.toggle("Bank fees", true) wipe() my().inToday = 0 day()
  T.ok("less than $1,500 in the bank: $12 a week", from("Bank") == 12, "$" .. from("Bank"))
  T.purse(100, 1500) see() my().days = 6 wipe() my().inToday = 0 day()
  T.ok("from $1,500 on it is free", from("Bank") == 0, "$" .. from("Bank"))
  T.slide("Sales tax", 7) wipe() my().outToday, my().inToday, w.dark = 0, 0, true T.purse(50, 90000) see() w.dark = false see()
  T.ok("another save's money is neither income nor spending", my().inToday == 0 and my().outToday == 0 and T.purse() == 50, T.says("Today"))
end)

T.case("bills", function()
  start(5000)
  T.slide("Sales tax", 0) T.slide("Income tax", 0) T.choose("Lifestyle", "Nothing") T.slide("Interest on late bills, a day", 2)
  T.mark() T.press("Pay what I can now") T.ok("nothing is open", T.told("nothing is open") and T.purse() == 5000, T.notices())
  T.emit("bill", {from = "Clinic", what = "a bandage", amount = 100}) T.emit("bill", {from = "Tow truck", what = "your car", amount = 60}) T.wait(100)
  T.ok("another mod sends two", owe() == 160 and T.says("Open bills") == "$160" and T.says("Oldest") == "Clinic, a bandage: $100", T.says("Oldest"))
  T.purse(120) see() my().outToday = 0 T.mark() T.press("Pay what I can now")
  T.ok("the oldest first", T.purse() == 0 and from("Clinic") == 0 and from("Tow truck") == 40 and T.told("$40 still open"), T.notices())
  T.ok("paid in time: a better score", my().score == 602, my().score .. " after 600")
  see() T.ok("paying is not spending", my().outToday == 0, T.says("Today"))
  T.mark() T.press("Pay what I can now") T.ok("an empty wallet", T.told("no cash") and owe() == 40, T.notices())
  wipe() my().score = 600 T.press("Test: a bill of $25") T.ok("the test bill", owe() == 25, "$" .. owe())
  wipe() T.emit("bill", {from = "Clinic", what = "a cast", amount = 100}) T.wait(100)
  T.mark() day() T.ok("the first day it only waits", owe() == 100 and my().score == 603, "$" .. owe() .. ", score " .. my().score)
  day() T.ok("after two days it is late: $15, and a worse score", owe() == 115 and my().score == 588 and T.told("clinic is late: $15 fee") and T.says("Open bills") == "$115, some are late", "$" .. owe() .. ", score " .. my().score)
  day() T.ok("from then on 2 % a day", owe() == 118 and my().score == 584, "$" .. owe() .. ", score " .. my().score)
  T.purse(118) see() T.press("Pay what I can now") T.ok("paid late: no better score", owe() == 0 and my().score == 584, "score " .. my().score) see()
  T.slide("Leave this in my wallet", 200) T.purse(500) see()
  T.press("Test: a bill of $25") T.emit("bill", {from = "Clinic", what = "pills", amount = 400}) T.wait(100)
  T.mark() T.set("nextCollect", 0) tick()
  T.ok("collected by itself, down to what you keep", T.purse() == 200 and owe() == 125 and T.told("$300 for your bills"), "$" .. T.purse() .. " left, $" .. owe() .. " open")
  see() T.set("nextCollect", 0) tick() T.ok("the rest stays yours", T.purse() == 200 and select(2, T.purse()) == 50000, "$" .. T.purse())
  T.toggle("Tell me about it", false) T.purse(1000) see() T.mark() T.set("nextCollect", 0) tick()
  T.ok("without a word, if you like", owe() == 0 and T.notices() == "", T.notices())
  manual() for i = 1, 25 do T.emit("bill", {from = "Shop " .. i, what = "things", amount = 10}) end T.wait(100)
  T.ok("the list does not grow for ever, no dollar is lost", #my().bills == 20 and owe() == 250, #my().bills .. " bills, $" .. owe())
  -- L3-4: with a full list a fine lost its number: paid, the record never heard of it, and taken back, it stayed open
  T.emit("bill", {from = "Police", what = "speeding", amount = 150, kind = "fine", offence = "x:20"}) T.wait(100)
  T.ok("a fine keeps a bill of its own when the list is full", owe() == 400 and my().bills[#my().bills].offence == "x:20" and my().bills[#my().bills].left == 150, #my().bills .. " bills")
  T.emit("bill_drop", {from = "court", offence = "x:20", amount = 150}) T.wait(100) T.ok("taken back: it falls away", owe() == 250, "$" .. owe())
  T.emit("bill", {from = "Police", what = "a red light", amount = 90, kind = "fine", offence = "x:21"}) T.wait(100) T.purse(5000) see() T.mark() T.press("Pay what I can now") T.wait(100)
  local told, paid = T.sent("record_set") T.ok("paid: the record hears of it", owe() == 0 and told == 1 and paid.id == "x:21", told .. " times")
  for i = 1, 45 do T.emit("bill", {from = "Police", what = "a fine", amount = 10, kind = "fine", offence = "y:" .. i}) end T.wait(100)
  T.ok("fines have an end too: forty lines, no dollar lost", #my().bills == 40 and owe() == 450, #my().bills .. " bills, $" .. owe()) wipe()
  -- L3-5: a late bill grew without an end; past the largest whole number the accounting of the day stopped with an error
  T.slide("Interest on late bills, a day", 10) T.emit("bill", {from = "Clinic", what = "a cast", amount = 100}) T.wait(100) my().bills[1].left, my().bills[1].age = 1950000000, 5 day()
  T.ok("a late bill stops growing at two billions", my().bills[1].left == 2000000000, "$" .. my().bills[1].left) day() T.ok("and stays there", my().bills[1].left == 2000000000 and math.type(my().bills[1].left) == "integer", "$" .. my().bills[1].left) wipe()
end)

T.case("health insurance", function()
  start() T.choose("Lifestyle", "Nothing")
  T.press("Take out or cancel health insurance") T.ok("taken out", T.says("Health insurance") == "yes", T.says("Health insurance"))
  T.emit("bill", {from = "Hospital", what = "a night", amount = 1000, kind = "medical"}) T.emit("bill", {from = "Workshop", what = "a door", amount = 100}) T.wait(100)
  T.ok("it pays 80 % of medical bills, nothing else", from("Hospital") == 200 and from("Workshop") == 100, "$" .. from("Hospital"))
  wipe() day() T.ok("$30 a day", from("Health insurance") == 30, "$" .. owe())
  T.press("Take out or cancel health insurance") wipe() day()
  T.emit("bill", {from = "Hospital", what = "a night", amount = 1000, kind = "medical"}) T.wait(100)
  T.ok("cancelled: you pay it all", from("Health insurance") == 0 and from("Hospital") == 1000, "$" .. owe())
end)

T.case("the loan", function()
  start(0) T.choose("Lifestyle", "Nothing") T.slide("Income tax", 10) T.slide("Sales tax", 0)
  T.mark() T.press("Pay the loan back now") T.ok("nothing to pay back", T.told("you have no loan"), T.notices())
  T.choose("Loan", "$1000") my().score = 650
  T.press("Take the loan") see()
  T.ok("$1,000 in the wallet, and it is no income", T.purse() == 1000 and my().inToday == 0 and T.says("Your loan") == "$1000 left, 10 days", T.says("Your loan"))
  T.mark() T.press("Take the loan") T.ok("one at a time", T.told("still have a loan") and T.purse() == 1000, T.notices())
  local sum, days = 0, 0
  while my().loan and days < 20 do day() sum, days = sum + from("Bank"), days + 1 wipe() end
  T.ok("ten days, 2 % interest a day on what is left", days == 10 and sum == 1000 + 110, "$" .. sum .. " in " .. days .. " days")
  for _, s in ipairs({{560, "$2500", 1000}, {640, "$5000", 2500}, {490, "$500", 0}}) do
    my().score = s[1] T.choose("Loan", s[2]) T.purse(0) T.mark() T.press("Take the loan")
    T.ok("a score of " .. s[1] .. ": " .. (s[3] > 0 and "$" .. s[3] .. " at most" or "nothing"), T.purse() == 0 and T.told(s[3] > 0 and "$" .. s[3] .. " at most" or "you get nothing"), T.notices())
  end
  for _, s in ipairs({{600, 35}, {700, 20}, {760, 10}}) do
    my().score, my().loan = s[1], nil T.choose("Loan", "$1000") T.purse(0) see() T.press("Take the loan") see() wipe() day()
    T.ok("a score of " .. s[1] .. ": $" .. s[2] .. " interest on the first day", from("Bank") == 100 + s[2], "$" .. from("Bank"))
  end
  local score = my().score wipe() T.purse(900) see() my().outToday = 0 T.press("Pay the loan back now") see()
  T.ok("paid back at once: $900, a better score", T.purse() == 0 and T.says("Your loan") == "none" and my().score > score and my().outToday == 0, "$" .. T.purse())
  my().frozen = 2 T.mark() T.press("Take the loan") T.ok("not while the account is frozen", T.told("under investigation") and T.purse() == 0, T.notices())
  my().frozen = 0 T.emit("bill", {from = "Clinic", what = "pills", amount = 50}) T.wait(100) day(2) T.mark() T.press("Take the loan")
  T.ok("not with late bills", T.told("late bills") and T.purse() == 0, T.notices())
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 60}) T.wait(100) T.mark() T.need("say")() T.wait(60) local _, e = T.sent("economy")
  T.ok("the others hear which ones are late", e and e.late == true and #e.lates == 1 and e.lates[1].from == "Clinic" and e.lates[1].what == "pills", vh.json.encode(e and e.lates or {}))
end)

T.case("bankruptcy", function()
  start(700) T.choose("Lifestyle", "Nothing")
  T.emit("bill", {from = "Hospital", what = "an operation", amount = 1999}) T.wait(100)
  T.mark() T.press("Declare bankruptcy") T.ok("not below $2,000", T.told("$2,000 or more") and T.purse() == 700 and owe() == 1999, T.notices())
  T.press("Test: a bill of $25") my().put.fund = 3000
  T.press("Declare bankruptcy") see()
  T.ok("debts, cash and investments are gone", owe() == 0 and T.purse() == 0 and T.says("Invested") == "$0" and T.says("Credit score") == "300, bad", T.says("Credit score"))
  T.ok("the account is not touched", select(2, T.purse()) == 50000 and my().outToday == 0, "$" .. select(2, T.purse()))
  my().score = 800 T.mark() T.press("Take the loan") T.ok("no loan", T.told("10 more days") and T.purse() == 0, T.notices())
  day(10) my().score = 800 T.press("Take the loan") T.ok("after ten days there is one again", T.purse() == 1000, "$" .. T.purse())
end)

T.case("investments", function()
  start(20000) T.slide("Sales tax", 0) T.choose("Lifestyle", "Nothing") T.choose("Bank looks at deposits", "Never")
  T.choose("Where", "Savings") T.choose("How much", "$10000")
  T.press("Pay in from my wallet") see()
  T.ok("$10,000 in, and it is no spending", T.purse() == 10000 and T.says("Savings") == "$10000" and my().outToday == 0, T.says("Savings"))
  day() T.ok("savings: 0.2 % a day", T.says("Savings") == "$10020", T.says("Savings"))
  T.choose("Where", "Index fund") T.press("Pay in from my wallet") see() luck(.5) day() T.ok("the fund: 0.4 % on average", T.says("Index fund") == "$10040", T.says("Index fund"))
  my().put = {savings = 0, fund = 0, shares = 10000} day() T.near("shares: 0.7 % on average", my().put.shares, 10070)
  my().put.shares, my().put.fund = 10000, 10000 luck(0) day()
  T.ok("a bad day: shares lose a lot, the fund a little", my().put.shares < 9000 and my().put.fund > 9500 and my().put.fund < 10000, T.says("Shares") .. ", fund " .. T.says("Index fund"))
  T.purse(100) wipe() T.mark() T.press("Pay in from my wallet") T.ok("not more than you have", T.told("not paid in") and T.purse() == 100, T.notices())
  my().put.fund = 7000 see() my().inToday = 0
  T.press("Pay out to my wallet") see()
  T.ok("out: $5,000 at a time, no income", T.purse() == 5100 and T.says("Index fund") == "$2000" and my().inToday == 0, "$" .. T.purse())
  T.press("Pay out to my wallet") see() T.ok("then the rest", T.purse() == 7100 and T.says("Index fund") == "$0", "$" .. T.purse())
  T.mark() T.press("Pay out to my wallet") T.ok("there is nothing left", T.told("nothing in index fund") and T.purse() == 7100, T.notices())
  T.press("Test: a bill of $25") T.mark() T.choose("How much", "$100") T.press("Pay in from my wallet")
  T.ok("open bills first", T.told("open bills first") and T.purse() == 7100, T.notices())
  wipe() my().frozen, my().put.fund = 2, 500 T.mark() T.press("Pay in from my wallet") T.press("Pay out to my wallet")
  T.ok("nothing moves while it is frozen", T.told("frozen for 2 more days") and T.purse() == 7100 and my().put.fund == 500, T.notices())
  local opened T.fakeVh("open_page", function(t) opened = t return true end)
  T.press("Open the investments") T.ok("the button leads there", opened == "Investments", tostring(opened))
  T.press("Open the car office") T.ok("and this one to the car office", opened == "Car and licence", tostring(opened))
end)

T.case("the bank looks at deposits", function()
  start(5000, 0) T.toggle("A freeze takes your bank balance", false) T.slide("Income tax", 0) T.slide("Sales tax", 0)
  local function put(amount) T.purse(5000, select(2, T.purse()) + amount) see() end
  local function new(how) fresh() T.purse(5000, 0) see() T.choose("Bank looks at deposits", how) T.mark() end
  new("Normal") put(9000) T.ok("one below $10,000 is nothing", my().suspicion == 0 and T.says("Account") == "in order", T.says("Account"))
  put(9000) put(9000) T.ok("three just below it are noticed", my().suspicion > 0, "suspicion " .. my().suspicion)
  new("Normal") put(10000) T.ok("$10,000 at once is noticed", my().suspicion > 0 and my().frozen == 0, "suspicion " .. my().suspicion)
  put(10000) T.ok("the next one: reported, you are told", T.told("deposits have been reported") and T.says("Account") == "being watched", T.notices())
  put(10000) T.ok("too much of it: frozen for three days", my().frozen == 3 and T.told("frozen for 3 days") and T.says("Account") == "under investigation, 3 days", T.says("Account"))
  local s = 60 my().frozen, my().suspicion = 0, s wipe() day() T.ok("a quiet day and it is forgotten a little", my().suspicion < s, "suspicion " .. my().suspicion)
  new("Strict") put(10000) T.ok("strict: reported the first time", T.told("deposits have been reported"), "suspicion " .. my().suspicion)
  new("Never") put(500000) T.ok("never: nobody asks", my().suspicion == 0 and my().frozen == 0 and T.notices() == "", "suspicion " .. my().suspicion)
  new("Normal") T.purse(20000, 0) see() T.mark() T.choose("Where", "Savings") T.choose("How much", "$10000") T.press("Pay in from my wallet")
  T.ok("investments count as well", my().suspicion > 0, "suspicion " .. my().suspicion)
end)

T.case("the frozen account", function()
  start(5000, 50000) T.choose("Lifestyle", "Nothing") T.slide("Income tax", 10) T.slide("Sales tax", 7)
  T.toggle("A freeze takes your bank balance", true)
  T.press("Test: freeze the account") tick(8)
  T.ok("the balance is held", bank() == 1 and T.says("Held by the bank") == "$49999, 3 days" and T.told("$49999 is held"), T.says("Held by the bank"))
  T.ok("that is neither spending nor income", my().outToday == 0 and T.purse() == 5000, T.says("Today"))
  T.purse(5000, 2001) tick(8) T.ok("what comes in meanwhile is held too", bank() == 1 and my().held == 51999, T.says("Held by the bank"))
  my().inToday = 0 day(2) tick(8) T.ok("not before the three days are over", bank() == 1, "$" .. bank())
  T.mark() day() tick(8)
  T.ok("three days later it is all back", bank() == 52000 and T.says("Held by the bank") == "nothing" and T.told("$51999 is back"), "$" .. bank())
  T.ok("and it is no income", my().inToday == 0, T.says("Today"))
  T.mark() T.press("Pay the last held money back again") tick(8) T.ok("not twice", T.told("nothing is missing") and bank() == 52000, "$" .. bank())
  T.purse(5000, 1) T.set("seenBank", nil) T.set("seenCash", nil) see() T.press("Pay the last held money back again") tick(8)
  T.ok("an old save with the empty account: back again", bank() == 52000, "$" .. bank())
  T.purse(5000, 1) T.set("seenBank", nil) T.set("seenCash", nil) see() T.mark() T.press("Pay the last held money back again") tick(8)
  T.ok("but only once: spent is spent", T.told("nothing is missing") and bank() == 1, "$" .. bank())
  T.purse(5000, 52000) T.set("seenBank", nil) T.set("seenCash", nil) see()
  T.press("Test: freeze the account") tick(8) T.press("End the investigation now") tick(8)
  T.ok("the investigation ended by hand", bank() == 52000 and my().frozen == 0 and my().held == 0, "$" .. bank())
  T.press("Test: freeze the account") tick(8) T.purse(5000, 52000) T.emit("player_spawned", {}) T.wait(100) tick(8)
  T.ok("a save from before the freeze still has it: held once", bank() == 1 and my().held == 51999, "$" .. bank() .. " and $" .. my().held)
  T.press("End the investigation now") tick(8) T.ok("and paid back once", bank() == 52000 and my().held == 0, "$" .. bank())
  T.toggle("A freeze takes your bank balance", false) T.press("Test: freeze the account") tick(8)
  T.ok("switched off: the account is left alone", bank() == 52000 and T.says("Held by the bank") == "frozen, 3 days", T.says("Held by the bank"))
end)

T.case("the driving test", function()
  start() T.choose("Lifestyle", "Nothing")
  local function failed(what, text, set)
    w.car, w.ms, w.wanted = true, 12, 0 T.press("Take the driving test ($48)") tick(2) T.mark() set() tick()
    T.ok("failed: " .. what, T.told(text) and T.need("test") == nil and not my().licence, T.notices())
  end
  T.mark() T.press("Take the driving test ($48)") T.ok("not on foot", T.told("sit in a car first") and owe() == 0, T.notices())
  failed("you left the car", "you left the car", function() w.car = nil end)
  T.ok("it costs $48", owe() == 48, "$" .. owe())
  failed("the police", "police are after you", function() w.wanted = 1 end)
  failed("a crash", "that was a crash", function() w.ms = 0 end)
  failed("more than 70 mph", "much too fast", function() w.ms = 32 end)
  failed("hardly drove", "hardly drove", function() T.need("test").till = vh.ticks() end)
  w.car, w.ms, w.wanted = true, 12, 0 T.press("Take the driving test ($48)")
  T.ok("two minutes to go", T.says("Driving licence"):find("test: 1[12]%d s") == 1, T.says("Driving licence"))
  tick(5) w.ms = 5 tick() T.ok("hard braking is no crash", T.need("test") ~= nil, T.says("Driving licence"))
  w.ms = 30 tick(27) T.ok("the way counts", T.need("test").way >= 800 and T.need("test").way < 900, T.says("Driving licence"))
  T.need("test").till = vh.ticks() T.mark() tick()
  T.ok("passed", my().licence == true and T.told("passed") and T.says("Driving licence") == "yes, 0 points" and T.says("Licence") == "yes", T.says("Driving licence"))
  T.mark() T.press("Take the driving test ($48)") T.ok("one is enough", T.told("you have a licence") and T.need("test") == nil, T.notices())
end)

T.case("car, insurance and points", function()
  start() T.choose("Lifestyle", "Nothing")
  T.mark() T.press("Register this car ($85)") T.ok("not on foot", T.told("sit in the car") and owe() == 0 and T.says("This car") == "you are on foot", T.notices())
  w.car, w.stolen = true, true T.mark() T.press("Register this car ($85)") T.ok("not a stolen one", T.told("reported stolen") and owe() == 0, T.notices())
  w.stolen = false T.press("Register this car ($85)")
  T.ok("registered for $85", owe() == 85 and T.says("This car") == "registered, not insured" and T.says("Registered cars") == "1", T.says("This car"))
  T.mark() T.press("Register this car ($85)") T.ok("not twice", T.told("registered already") and owe() == 85, T.notices())
  T.press("Car insurance: take out or cancel") my().cars.OTHER = "Another car"
  T.ok("insured", T.says("This car") == "registered, insured", T.says("This car"))
  local function week() my().days = 4 wipe() day() return from("Motor vehicle office"), from("Car insurance") end
  local tax, cover = week() T.ok("two cars a week: $12 road tax and $40 insurance each", tax == 24 and cover == 80, "$" .. tax .. " and $" .. cover)
  T.emit("points", {points = 4}) T.wait(100) T.ok("no licence, no points", my().points == 0, my().points .. " points")
  my().licence = true T.emit("points", {points = 4}) T.wait(100) T.ok("four points", T.says("Driving licence") == "yes, 4 points", T.says("Driving licence"))
  tax, cover = week() T.ok("the insurance is dearer with points", tax == 24 and cover > 80, "$" .. cover)
  my().days = 6 day() T.ok("a week later one point less", my().points == 3, my().points .. " points")
  T.mark() T.emit("points", {points = 9}) T.wait(100)
  T.ok("twelve: suspended for a week", T.says("Licence") == "suspended" and T.says("Driving licence") == "suspended, 7 days" and T.told("suspended for 7 days"), T.says("Driving licence"))
  T.mark() T.press("Take the driving test ($48)") T.ok("no new test meanwhile", T.told("suspended for 7 more days") and T.need("test") == nil, T.notices())
  day(6) T.ok("six days later not yet", T.says("Licence") == "suspended", T.says("Driving licence"))
  day() T.ok("after a week you drive again, with no points", T.says("Driving licence") == "yes, 0 points", T.says("Driving licence"))
  T.press("Car insurance: take out or cancel") T.press("Take this car off the register")
  T.ok("off the register", T.says("This car") == "not registered" and T.says("Registered cars") == "1", T.says("This car"))
  T.mark() T.press("Take this car off the register") T.ok("only a registered one", T.told("one of your registered cars"), T.notices())
  for i = 1, 19 do my().cars["X" .. i] = "car" end T.mark() T.press("Register this car ($85)") T.ok("20 cars are the limit", T.told("20 cars are the limit") and T.says("Registered cars") == "20", T.notices())
end)

T.case("caught without papers", function()
  start() T.toggle("Licence and papers are required", true)
  local function star(set) wipe() T.set("papersFine", -1) if set then set() end T.emit("wanted_changed", {was = 0, level = 1}) T.wait(100) return from("Police") end
  T.ok("on foot nobody asks", star() == 0, "$" .. owe())
  w.car = true T.mark() T.ok("nothing at all: $550", star() == 550 and T.told("no licence, not registered, not insured, $550"), T.notices())
  T.emit("wanted_changed", {was = 0, level = 1}) T.wait(100) T.ok("once a day", from("Police") == 550, "$" .. from("Police"))
  T.ok("without a licence: $300", star(function() T.press("Register this car ($85)") T.press("Car insurance: take out or cancel") wipe() end) == 300, "$" .. from("Police"))
  T.ok("not insured: $150", star(function() my().licence, my().carInsured = true, false end) == 150, "$" .. from("Police"))
  T.ok("all in order: nothing", star(function() my().carInsured = true end) == 0, "$" .. from("Police"))
  T.ok("a suspended licence is none", star(function() my().suspended = 3 end) == 300, "$" .. from("Police"))
  wipe() T.set("papersFine", -1) T.emit("wanted_changed", {was = 1, level = 2}) T.wait(100) T.ok("a second star: they have asked already", owe() == 0, "$" .. owe())
  T.emit("police_supremacy", {}) T.wait(100) T.ok("Police Supremacy asks for itself", star() == 0, "$" .. owe())
  T.set("policeAt", -99999) T.toggle("Licence and papers are required", false) T.ok("not required: nobody asks", star() == 0, "$" .. owe())
end)

T.case("what the others hear", function()
  start() w.car = true
  local function heard() T.mark() T.set("nextSay", 0) tick(2) local n, v = T.sent("economy") return n > 0 and v or {} end
  T.toggle("Licence and papers are required", true) T.press("Test: a bill of $25")
  local v = heard() T.ok("what you owe, and your papers", v.owe == 25 and v.papers and v.papers.licence == false and v.papers.registered == false and v.papers.insured == false, "$" .. tostring(v.owe))
  my().licence, my().carInsured = true, true T.press("Register this car ($85)") v = heard()
  T.ok("all in order", v.papers.licence == true and v.papers.registered == true and v.papers.insured == true and v.papers.suspended == false, "owes $" .. tostring(v.owe))
  local function line(peek) T.mark() T.emit("day_ask", {peek = peek}) T.wait(150) local _, d = T.sent("day_line") return type(d) == "table" and d.text or "nothing" end
  T.ok("the overview", line(true) == "bills $110", line(true))
  my().inToday, my().outToday = 300, 40 T.choose("Lifestyle", "Nothing") T.slide("Income tax", 0) day()
  T.ok("the morning report", line() == "last day in $300, out $40, open bills $110", line())
  wipe() T.ok("nothing open", line(true) == "no open bills", line(true))
  my().frozen = 2 T.ok("a frozen account", line(true) == "account frozen", line(true))
end)

T.case("the money card", function()
  start(1234, 5678) T.toggle("Money card while the phone is out", true)
  local shown = {}
  local v = T.need("_ENV").vh
  local text = v.draw_text
  local widget, spots = nil, {}
  T.fakeVh("draw_text", function(t, x, ...) shown[#shown + 1] = t spots[t] = x return text(t, x, ...) end)
  T.fakeVh("shown", function(what) if what == "money" and widget then return true, widget end return false end)
  local function look() T.wait(400) shown = {} T.wait(200) return table.concat(shown, " ") end
  T.ok("the phone is away: no card", look() == "", look())
  w.phone = 0 T.press("Test: a bill of $25") my().loan = {left = 700, rate = .02, days = 7}
  local card = look()
  T.ok("wallet, bank, bills, loan, next accounting", card:find("Wallet $1,234 Bank $5,678 Open bills $25 Next accounting 24 h Loan $700", 1, true) ~= nil, card:sub(1, 120))
  T.shot("money card")
  widget = {x = .88, y = .02, w = .11, h = .05} card = look()
  T.ok("the menu's Money widget is on: only what it does not have, beside it", card:find("Bills Open bills $25 Next accounting 24 h Loan $700", 1, true) == 1 and not card:find("Bank", 1, true) and spots.Bills < .88 - .14 and spots["$25"] < .88, card:sub(1, 80))
  T.shot("money card beside the widget") widget = nil
  T.toggle("Money card while the phone is out", false) T.ok("switched off: no card", look() == "", look())
  T.toggle("Money card while the phone is out", true) w.phone = -1 T.ok("put away again: gone", look() == "", look())
end)

T.case("the game's own day", function()
  start() T.choose("Lifestyle", "Drifter")
  T.ok("a whole day to go", T.says("Next accounting") == "in 24 game hours", T.says("Next accounting"))
  w.minute = w.minute + 600 tick() T.ok("ten hours later", T.says("Next accounting") == "in 14 game hours" and my().days == 0, T.says("Next accounting"))
  w.minute = w.minute + 839 tick() T.ok("a minute before", my().days == 0 and owe() == 0, "$" .. owe())
  T.mark() w.minute = w.minute + 1 tick() T.ok("a day is over: the bills come", my().days == 1 and owe() == 20 and T.told("day 1"), T.notices())
  w.minute = 30 * 1440 + 23 * 60 T.set("lastClock", nil) T.set("minutes", 0) tick() w.minute, w.month = 1440 + 60, 1 tick()
  T.ok("the first of a month: two hours, not thirty days", T.need("minutes") == 120 and my().days == 1, T.need("minutes") .. " minutes")
  w.minute = w.minute - 30 tick() T.ok("the clock set back: nothing", T.need("minutes") == 120, T.need("minutes") .. " minutes")
  -- L3-1: a save that is days older stands later in its day; that was counted as hours that had passed, and could end the day
  w.minute = 20 * 1440 + 600 T.set("lastClock", nil) T.set("minutes", 0) tick() w.minute = 15 * 1440 + 900 tick()
  T.ok("a save from five days before, later in its day: no hour has passed", T.need("minutes") == 0 and my().days == 1, T.need("minutes") .. " minutes")
  w.minute = 15 * 1440 + 960 tick() T.ok("from there the clock counts on", T.need("minutes") == 60, T.need("minutes") .. " minutes")
  w.minute, w.month = 15 * 1440 + 1000, 5 tick() T.ok("a clock that jumps by months is no hour either", T.need("minutes") == 60, T.need("minutes") .. " minutes")
end)

T.case("an old save", function()
  start() T.choose("Lifestyle", "Nothing")
  load({score = 700, inToday = 0, outToday = 0, days = 5, bills = {{from = "Clinic", what = "pills", left = 40, age = 0}}, book = {"an old line"}, put = {savings = 1000}, licence = true,
        points = 2, carInsured = true, cars = {ABC = "Old car"}, loan = {left = 500, rate = .02, days = 5}})
  T.ok("all of it is there", owe() == 40 and my().score == 700 and T.says("Savings") == "$1000" and T.says("Driving licence") == "yes, 2 points" and T.says("Your loan") == "$500 left, 5 days", T.says("Driving licence"))
  day() T.ok("a day passes as before", my().days == 6 and from("Bank") == 110 and T.says("Savings") == "$1002", "$" .. owe())
  local _, w1 = T.phone("papers", "") local _, w2 = T.phone("invest", "") local _, w3 = T.phone("bank", "")
  T.ok("the apps know it", w1:find("valid", 1, true) and w2:find("$1,002", 1, true) and w3:find("$500", 1, true) == nil and w3:find("$400", 1, true) ~= nil, w3)
  load({score = "?", bills = "none", put = 7, cars = {1, 2}, loan = 3, stock = {rail = 5, port = {count = "x"}}, terms = {1, {amount = "y"}}, since = 4, taxed = {"z"}, last = 1})
  T.ok("a damaged one: a fresh start, no error", my().score == 600 and owe() == 0 and #my().terms == 0 and next(my().stock) == nil, "score " .. my().score)
  day() tick(2) T.ok("and it runs", my().days == 1, my().days .. " days")
end)

T.case("phone, Bank: bills", function()
  start(300, 5000) T.choose("Lifestyle", "Nothing") T.slide("Income tax", 10) T.slide("Sales tax", 7) T.toggle("Bank fees", true)
  T.toggle("Licence and papers are required", true) T.slide("Leave this in my wallet", 50)
  local _, words = T.phone("bank", "")
  T.ok("the first page", words:find("Account; Wallet $300; $5,000; Bills; none; Loan and credit; 600; Insurance; none", 1, true) ~= nil, words)
  _, words = T.phone("bank", "bills") T.ok("nothing is open", words:find("Nothing is open.", 1, true) ~= nil, words)
  T.mark() T.emit("bill", {from = "Clinic", what = "a cast", amount = 1200}) T.emit("bill", {from = "Tow truck", what = "your car", amount = 100}) T.emit("bill", {from = "Workshop", what = "a door", amount = 80}) T.wait(100)
  T.ok("a letter for a bill", letter("your bill, $80: a door"), select(2, letter("")))
  _, words = T.phone("bank", "bills") T.ok("three bills", words:find("To pay; $1,380; Clinic; a cast; $1,200; Tow truck; your car; $100; Workshop; a door; $80", 1, true) ~= nil, words)
  T.ok("and on the first page", item("bank", "", "Bills").right == "$1,380" and item("bank", "", "Bills").open == "bills" and item("bank", "bills", "Tow truck").open == "bill:2", item("bank", "", "Bills").right)
  T.mark()
  T.ok("paying asks first", tap("bank", "bill:2", "Pay from the account", "no") ~= nil and tap("bank", "bill:2", "Pay from the wallet", "no") ~= nil, tostring(tap("bank", "bill:2", "Pay from the wallet", "no")))
  T.ok("no: nothing happens", owe() == 1380 and T.purse() == 300 and bank() == 5000 and T.notices() == "", "$" .. owe())
  local score = my().score
  tap("bank", "bill:2", "Pay from the account") T.ok("on its way: not counted yet", T.told("$100 is on its way to tow truck") and owe() == 1380, T.notices())
  tick(4) T.ok("this bill is paid from the account, not the oldest", from("Tow truck") == 0 and owe() == 1280 and bank() == 4900 and T.purse() == 300 and T.told("$100 transferred to tow truck"), "account $" .. bank())
  T.ok("in time: a better score. No spending, no tax", my().score == score + 2 and my().outToday == 0 and T.purse() == 300, T.says("Today"))
  tap("bank", "bill:3", "Pay from the wallet") see() T.ok("the next one from the wallet", from("Workshop") == 0 and T.purse() == 220 and my().outToday == 0, "$" .. T.purse())
  T.ok("too little cash: a part of it", tap("bank", "bill:1", "Pay a part in cash: $220") ~= nil and T.purse() == 0 and from("Clinic") == 980, "$" .. from("Clinic") .. " left") see()
  grey("no cash at all", "bank", "bill:1", "Pay from the wallet", "No cash in your wallet")
  T.slide("Sales tax", 0) T.purse(0, 980) see() grey("a dollar stays in the account", "bank", "bill:1", "Pay from the account", "Not enough in the account")
  grey("the same for all of them", "bank", "bills", "Pay all from the account", "Not enough in the account")
  T.purse(0, 5000) see() my().frozen = 2 grey("not while it is frozen", "bank", "bill:1", "Pay from the account", "The account is frozen") my().frozen = 0
  _, words = T.phone("bank", "bill:7") T.ok("a page of a bill that is gone", words:find("This bill is paid.", 1, true) ~= nil, words)
  T.press("Test: a bill of $25") T.mark()
  T.ok("all of them: it asks", tap("bank", "bills", "Pay all from the account", "no") == "Pay all open bills, $1,005, from your account?" and owe() == 1005, "$" .. owe())
  tap("bank", "bills", "Pay all from the account") tick(4) T.ok("all paid in one transfer", owe() == 0 and bank() == 3995 and T.told("$1005 transferred to all open bills"), "account $" .. bank())
  _, words = T.phone("bank", "book") T.ok("the bookings", words:find("Bookings; Today 12:00  Test: $25 paid; Today 12:00  Clinic: $980 paid", 1, true) == 1, words)
  T.press("Test: a bill of $25") day(2) _, words = T.phone("bank", oldest()) T.ok("a late one says so", words:find("late: it grows every day", 1, true) ~= nil and item("bank", "bills", "To pay").tone == "bad", words)
  wipe() T.purse(200) see() T.press("Test: a bill of $25")
  item("bank", "bills", "Pay by themselves").on() T.set("nextCollect", 0) tick(2) T.ok("not by themselves: it stays open", owe() == 25 and item("bank", "bills", "Pay by themselves").right == "off", "$" .. owe())
  item("bank", "bills", "Pay by themselves").on() T.set("nextCollect", 0) tick(2) T.ok("by themselves", owe() == 0 and T.purse() == 175, "$" .. owe())
end)

T.case("phone, Bank: a transfer that goes wrong", function()
  start(300, 5000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0)
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 200}) T.wait(100)
  local arrive, way = slow() my().put.savings = 500
  T.mark() tap("bank", oldest(), "Pay from the account") tick(4) T.ok("the account has not moved: it waits", my().sent ~= nil and owe() == 200, T.notices())
  T.mark() tap("invest", "fund:savings", "Pay out to the account") T.ok("one at a time", T.told("still on its way") and my().put.savings == 500 and #way == 1, T.notices())
  late() way[1] = nil T.mark() tick(2) T.ok("it did not arrive: the bill stays", my().sent == nil and owe() == 200 and T.told("did not go through") and bank() == 5000, T.notices())
  tap("bank", "bills", "Pay all from the account") late() way[1] = nil T.mark() tick(2) T.ok("the same for all of them", owe() == 200 and T.told("did not go through"), T.notices())
  tap("bank", oldest(), "Pay from the account") tick(2) arrive(150) T.mark() tick(3)
  T.ok("only $150 arrive: only they are paid", owe() == 50 and bank() == 4850 and my().sent == nil and T.told("$150 transferred"), "$" .. owe() .. " open")
  T.emit("bill", {from = "Tow truck", what = "your car", amount = 100}) T.wait(100) tap("bank", "bills", "Pay all from the account") tick(2) arrive(90) tick(3)
  T.ok("the same for all of them: the oldest first", from("Clinic") == 0 and from("Tow truck") == 60 and bank() == 4760, "$" .. owe() .. " open") wipe()
  for i = 1, 3 do T.emit("bill", {from = "Somebody", what = "a house " .. i, amount = 1000000}) end T.wait(100) T.purse(300, 4000000) see()
  T.mark() tap("bank", "bills", "Pay all from the account") T.ok("three millions are too much at once", T.told("$2,000,000 at a time") and bank() == 4000000 and #way == 0, T.notices())
  my().bills = {my().bills[1]} T.fakeVh("bank_take", function() return false, "the bank is closed" end)
  T.mark() tap("bank", oldest(), "Pay from the account") T.ok("refused: it says why", T.told("the bank is closed") and my().sent == nil and owe() == 1000000, T.notices())
end)

T.case("phone, Bank: nothing is paid twice", function()
  start(1000, 5000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0)
  local arrive, way = slow()
  local function clinic() manual() wipe() see() T.emit("bill", {from = "Clinic", what = "a cast", amount = 200}) T.wait(100) return T.purse() + bank() end
  local ON = "A transfer for your bills is on its way"
  local had = clinic() local account, wallet = item("bank", oldest(), "Pay from the account"), item("bank", oldest(), "Pay from the wallet")      -- as they stood on the page
  local all = item("bank", "bills", "Pay all from the account")
  account.on() T.mark() account.on() wallet.on() all.on() T.ok("a second payment is refused", #way == 1 and T.purse() == 1000 and T.told("on its way"), T.notices())
  grey("and grey: from the account", "bank", oldest(), "Pay from the account", ON) grey("from the wallet", "bank", oldest(), "Pay from the wallet", ON)
  grey("all of them", "bank", "bills", "Pay all from the account", ON)
  arrive() tick(4) T.ok("paid once", T.purse() + bank() == had - 200 and owe() == 0, "paid $" .. had - T.purse() - bank())
  T.mark() wallet.on() account.on() T.ok("the old buttons of a paid bill do nothing", #way == 0 and T.purse() + bank() == had - 200, T.notices())
  had = clinic() account = item("bank", oldest(), "Pay from the account") my().bills[1].left = 215 T.mark() account.on() T.ok("it has grown since the question: it asks anew", #way == 0 and owe() == 215 and T.told("have changed"), T.notices())
  had = clinic() tap("bank", oldest(), "Pay from the account") T.set("nextCollect", 0) tick(2) arrive() tick(3) see()
  T.ok("meanwhile they do not pay by themselves", T.purse() + bank() == had - 200 and owe() == 0, "paid $" .. had - T.purse() - bank())
  had = clinic() tap("bank", "bills", "Pay all from the account") T.press("Pay what I can now") arrive() tick(4)
  T.ok("nor with the button of the menu", T.purse() + bank() == had - 200 and owe() == 0, "paid $" .. had - T.purse() - bank())
  had = clinic() tap("bank", "bills", "Pay all from the account") T.mark() T.press("Declare bankruptcy") T.ok("no bankruptcy meanwhile", T.told("wait until your transfer") and owe() == 200, T.notices())
  T.emit("bill", {from = "Tow truck", what = "your car", amount = 100}) T.wait(100) arrive() tick(4)
  T.ok("a bill that comes meanwhile stays open", owe() == 100 and from("Tow truck") == 100 and T.purse() + bank() == had - 200, "$" .. owe() .. " open")
  had = clinic() all = item("bank", "bills", "Pay all from the account") T.emit("bill", {from = "Tow truck", what = "your car", amount = 100}) T.wait(100) all.on() arrive() tick(4)
  T.ok("nor is one paid that the question did not count", owe() == 100 and T.purse() + bank() == had - 200, "$" .. owe() .. " open")
end)

-- What you own is the account, what the bank holds, and what is invested, less your bills. It must be the same before and after a
-- booking, whenever that arrives and whatever happens to you meanwhile. The purse books, the test says when.
T.case("a booking on its way: nothing is lost, nothing comes twice", function()
  start(0, 50000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 0) T.choose("Bank looks at deposits", "Never") T.toggle("A freeze takes your bank balance", true)
  local key = mods().model_key(vh.native("PLAYER::PLAYER_PED_ID"))
  T.later(function() mods().store.set("who_77", nil) end)
  dial("invest", "fund:shares", "From", "Account") dial("invest", "fund:shares", "How much", "$1,000")
  local arrive, way
  local function own() return bank() + my().held + my().put.shares - owe() end
  local function wait() local t = T.need("moving") if t then t.till = vh.ticks() + 3000 end T.set("sentTill", vh.ticks() + 8000) tick(3) end      -- seven seconds, and nothing has moved
  local BOOK = {
    {"a bill", function() T.emit("bill", {from = "Clinic", what = "a cast", amount = 1000}) T.wait(100) tap("bank", oldest(), "Pay from the account") return 49000 end},
    {"into shares", function() tap("invest", "fund:shares", "Pay in") return 50000 end},
    {"out of them", function() my().put.shares = 1000 tap("invest", "fund:shares", "Pay out to the account") return 51000 end},
    {"the bank takes it", function() my().frozen = 2 for _ = 1, 5 do if #way == 0 then tick() end end return 50000 end},
    {"and gives it back", function() my().held = 7000 for _ = 1, 5 do if #way == 0 then tick() end end return 57000 end}}
  local function other() local was = bank() T.fakeVh("model_key", function() return 0x77 end) T.purse(0, 200) T.emit("player_spawned", {}) T.wait(100) tick(2)
    T.fakeVh("model_key", function() return key end) T.purse(0, was) T.emit("player_spawned", {}) T.wait(100)
  end
  local function off() T.need("finish")() T.need("save")() end      -- the next case switches it off for real
  local EVENT = {
    {"you die", {
      {"before you see it", function() arrive() w.dead = true tick(3) respawn() end},
      {"while you lie there, and the clinic costs $500", function() w.dead = true tick() arrive() tick(3) local fee = math.min(500, bank() - 1) T.purse(0, bank() - fee) respawn() return -fee end},
      {"after it", function() w.dead = true tick(3) respawn() tick(2) arrive() end},
      {"and it never comes", function() w.dead = true tick(3) respawn() way[1] = nil tick(2) late() end}}},
    {"the game crashes", {
      {"after it", function() arrive() crash() end},
      {"and it comes later", function() crash() tick(3) arrive() end},
      {"and your save is from before it", function() way[1] = nil crash() tick(3) late() end},
      {"and you change the character at once", function() arrive() crash() tick(2) other() end},
      {"and the same before the account is read", function() arrive() crash() other() end},
      {"and your save is from another day", function() way[1] = nil crash() T.purse(0, bank() - 3000) tick(3) late() return -3000 end},
      {"your save is from before it, and you change the character", function() way[1] = nil crash() tick(3) other() end}}},
    {"another character", {
      {"at once", function() arrive() other() end},
      {"before it comes", function() local v = way[1] way[1] = nil other() T.purse(0, bank() + v) end},
      {"and it never comes", function() way[1] = nil wait() other() end}}},
    {"switched off", {
      {"at once", function() arrive() off() crash() end},
      {"before it comes", function() off() arrive() crash() end},
      {"and it never comes", function() way[1] = nil wait() off() crash() end}}}}
  for _, b in ipairs(BOOK) do
    for _, e in ipairs(EVENT) do
      local bad = {}
      for _, order in ipairs(e[2]) do
        clear() manual() T.purse(0, 50000) see() arrive, way = slow()
        local before = b[2]()
        local sent = #way
        local extra = order[2]() or 0
        way.fast = true w.dead = false tick(3)
        local function right() return own() == before + extra and not my().sent and not T.need("moving") and my().held == 0 end
        my().frozen = 0 for _ = 1, 10 do if not right() then T.set("nextMove", 0) tick() end end
        if sent ~= 1 or not right() then bad[#bad + 1] = order[1] .. ": $" .. own() - before - extra .. (sent ~= 1 and ", nothing was sent" or "") end
      end
      T.ok(b[1] .. ", " .. e[1], #bad == 0, table.concat(bad, "; "))
    end
  end
end)

T.case("the bank holds millions", function()
  start(0, 3500001) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 0) T.choose("Bank looks at deposits", "Never") T.toggle("A freeze takes your bank balance", true)
  T.press("Test: freeze the account") tick(6) T.set("nextMove", 0) tick(6)
  T.ok("taken in two parts", bank() == 1 and my().held == 3500000, "$" .. my().held)
  local arrive, way = slow() my().frozen, my().held = 0, 0 T.purse(0, 3500001) see() T.press("Test: freeze the account") tick(2) arrive() T.purse(0, bank() - 100000) tick(3)
  T.ok("what you spend in the same moment is not held", my().held == 2000000, "$" .. my().held) way[1] = nil way.fast = true late() tick(2) T.purse(0, 1500001) T.set("nextMove", 0) tick(6) T.ok("then the rest", my().held == 3500000, "$" .. my().held) way.fast = false
  T.press("End the investigation now") tick(2) arrive() tick(3) T.ok("the first two come back", bank() == 2000001 and my().held == 1500000, "$" .. bank())
  way[1] = nil way.fast = true late() tick(2) w.dead = true tick(2) respawn() T.set("nextMove", 0) tick(8)
  T.ok("you die before the rest: it still comes", bank() == 3500001 and my().held == 0, "$" .. bank())
  T.press("Test: freeze the account") tick(6) T.set("nextMove", 0) tick(6) T.purse(0, 3500001) respawn() tick(8)
  T.ok("a save from before the freeze: not twice", bank() + my().held == 3500001, "$" .. bank() + my().held)
  local function hold() way.fast = true for _ = 1, 3 do T.set("nextMove", 0) tick(5) end return bank() == 1 and my().held == 3500000 end
  T.ok("held again", hold(), "$" .. my().held) way.fast = false T.press("End the investigation now") tick(2) arrive() crash() tick(5) way[1], way.fast = nil, true late() tick(2) T.set("nextMove", 0) tick(8)
  T.ok("the game crashes between the two parts: both come", bank() == 3500001 and my().held == 0, "$" .. bank())
  T.press("Test: freeze the account") hold() T.purse(0, 501) way.fast = false tick(3) way[1] = nil T.purse(0, 3500001) crash() tick(3) late() way.fast = true tick(8)
  T.ok("it crashes while more is taken, your save is from before all that: not twice", bank() + my().held == 3500001, "$" .. bank() + my().held)
  T.press("End the investigation now") T.set("nextMove", 0) tick(8) T.set("nextMove", 0) tick(8) T.purse(0, 1) see() T.press("Pay the last held money back again") tick(8)
  T.ok("paid back again: only what the bank gave back last", my().held == 0 and bank() <= 2000001, "$" .. bank())
end)

T.case("phone, Bank: loan and insurance", function()
  start(0, 5000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 10) T.choose("Loan", "$1000") my().score = 650
  local bar = item("bank", "loan", "Credit score 650") T.ok("the score", bar.right == "good" and math.abs(bar.value - 350 / 550) < .01, bar.right)
  T.ok("it asks, with the terms", tap("bank", "loan", "Take the loan", "no") == "Borrow $1,000 for 10 days at 2.0 % a day? The first instalment comes tomorrow." and T.purse() == 0 and not my().loan, tostring(item("bank", "loan", "Take the loan").confirm))
  dial("bank", "loan", "How much", "$2500") tap("bank", "loan", "Take the loan") see()
  T.ok("$2,500 in the wallet, no income", T.purse() == 2500 and my().loan.left == 2500 and my().inToday == 0, "$" .. T.purse())
  local _, words = T.phone("bank", "loan") T.ok("the page has it", words:find("Your loan; 10 days, 2.0 % a day; $2,500", 1, true) ~= nil and item("bank", "", "Loan and credit").right == "$2,500", words)
  T.purse(2499) see() grey("not enough to pay it back", "bank", "loan", "Pay it back from the wallet", "Not enough cash in your wallet")
  T.purse(2600) see() tap("bank", "loan", "Pay it back from the wallet", "no") T.ok("no: it stays", my().loan ~= nil and T.purse() == 2600, "$" .. T.purse())
  tap("bank", "loan", "Pay it back from the wallet") see() T.ok("paid back", my().loan == nil and T.purse() == 100, "$" .. T.purse())
  T.mark() T.press("Take the loan") T.ok("the row in the menu keeps its own amount", T.purse() == 1100, "row $1000, paid out $" .. T.purse() - 100) see() my().loan = nil
  my().score = 560 grey("more than the score allows", "bank", "loan", "Take the loan", "Your score does not allow that much")
  my().broke = 4 grey("after a bankruptcy", "bank", "loan", "Take the loan", "Not for 4 days after a bankruptcy") my().broke = 0
  my().frozen = 1 grey("frozen", "bank", "loan", "Take the loan", "Not while the account is frozen") my().frozen = 0
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 1900}) T.wait(100) grey("$1,900 are no reason for a bankruptcy", "bank", "loan", "Declare bankruptcy", "Only from $2,000 of debt")
  day(2) grey("late bills", "bank", "loan", "Take the loan", "Not with late bills")
  T.press("Test: a bill of $25") T.press("Test: a bill of $25") T.press("Test: a bill of $25") T.press("Test: a bill of $25") my().stock.rail = {count = 3, paid = 100} my().terms[1] = {amount = 100, now = 100, days = 2, rate = 0}
  T.ok("the last way out is a dangerous one", item("bank", "loan", "Declare bankruptcy").danger == true and tap("bank", "loan", "Declare bankruptcy", "no") ~= nil and owe() >= 2000, "$" .. owe())
  tap("bank", "loan", "Declare bankruptcy") see() T.ok("everything is gone, also shares and fixed deposits", owe() == 0 and T.purse() == 0 and T.need("invested")() == 0 and my().score == 300 and bank() == 5000, "$" .. T.need("invested")())
  T.ok("health insurance: it asks", tap("bank", "insurance", "Health insurance", "no") == "Take out health insurance for $30 a day?" and not my().insured, "") tap("bank", "insurance", "Health insurance")
  tap("bank", "insurance", "Car insurance") T.ok("both", my().insured and my().carInsured and item("bank", "", "Insurance").right == "health, car" and T.says("Health insurance") == "yes", item("bank", "", "Insurance").right)
  tap("bank", "insurance", "Health insurance") tap("bank", "insurance", "Car insurance") T.ok("cancelled", not my().insured and not my().carInsured and item("bank", "", "Insurance").right == "none", item("bank", "", "Insurance").right)
end)

T.case("phone, Invest: deposits", function()
  start(20000, 30000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 10) T.choose("Bank looks at deposits", "Normal")
  local _, words = T.phone("invest", "") T.ok("the first page", words:find("All of it; Account $30,000, wallet $20,000; $0", 1, true) ~= nil and words:find("Mangrove Labs", 1, true) ~= nil, words)
  dial("invest", "fund:savings", "How much", "$1,000") dial("invest", "fund:savings", "From", "Wallet")
  grey("nothing to pay out", "invest", "fund:savings", "Pay out to the account", "There is nothing in it")
  T.ok("it asks", tap("invest", "fund:savings", "Pay in", "no") == "Put $1,000 into Savings?" and T.purse() == 20000, "") tap("invest", "fund:savings", "Pay in") see()
  T.ok("$1,000 from the wallet, no spending", T.purse() == 19000 and T.says("Savings") == "$1000" and my().outToday == 0, T.says("Savings"))
  dial("invest", "fund:savings", "From", "Account") tap("invest", "fund:savings", "Pay in") T.ok("from the account: not yet", my().put.savings == 1000, T.says("Savings"))
  tick(4) T.ok("then it is in, no spending", my().put.savings == 2000 and bank() == 29000 and T.purse() == 19000 and my().outToday == 0, "account $" .. bank())
  dial("invest", "fund:savings", "How much", "$20,000") T.ok("out: no more than there is", item("invest", "fund:savings", "Pay out to the account").right == "$2,000", item("invest", "fund:savings", "Pay out to the account").right)
  tap("invest", "fund:savings", "Pay out to the account") tick(4)
  T.ok("$2,000 to the account: no income, and the bank is not suspicious", my().put.savings == 0 and bank() == 31000 and my().inToday == 0 and my().suspicion == 0, "account $" .. bank())
  T.press("Test: a bill of $25") T.mark() tap("invest", "fund:fund", "Pay in") T.ok("open bills first", T.told("open bills first") and bank() == 31000, T.notices()) wipe()
  my().frozen, my().put.shares = 2, 500 T.mark() tap("invest", "fund:shares", "Pay in") tap("invest", "fund:shares", "Pay out to the account") T.ok("frozen: nothing moves", T.told("frozen for 2 more days") and my().put.shares == 500 and bank() == 31000, T.notices()) my().frozen = 0
  T.fakeVh("bank_add", function() return false, "the bank is closed" end) T.mark() tap("invest", "fund:shares", "Pay out to the account") T.ok("refused: it is still there", my().put.shares == 500 and T.told("the bank is closed"), T.notices())
  local arrive, way = slow() tap("invest", "fund:shares", "Pay out to the account") tick() T.ok("on its way: out of the fund", my().put.shares == 0, my().put.shares .. "") late() way[1] = nil T.mark() tick(2)
  T.ok("never arrived: it is still there", my().put.shares == 500 and T.told("nothing was sold"), T.notices())
  tap("invest", "fund:shares", "Pay out to the account") tick() arrive(200) tick(3) T.ok("$200 of 500 arrive: 300 are still in it", my().put.shares == 300 and bank() == 31200, my().put.shares .. "")
  dial("invest", "fund:fund", "From", "Account") dial("invest", "fund:fund", "How much", "$1,000") tap("invest", "fund:fund", "Pay in") tick() late() way[1] = nil T.mark() tick(2)
  T.ok("paying in, and it never arrives: nothing in it", my().put.fund == 0 and bank() == 31200 and T.told("did not go through"), T.notices())
  tap("invest", "fund:fund", "Pay in") tick() arrive(400) tick(3) T.ok("$400 of 1,000 arrive: only they are in it", my().put.fund == 400 and bank() == 30800, my().put.fund .. "") my().put.fund = 0
  dial("invest", "terms", "From", "Account") dial("invest", "terms", "How much", "$1,000") tap("invest", "terms", "Pay in") tick() late() way[1] = nil tick(2) T.ok("a fixed deposit that never arrives", #my().terms == 0 and bank() == 30800, #my().terms .. "")
  tap("invest", "terms", "Pay in") tick() arrive(600) tick(3) T.ok("one of which $600 arrive", #my().terms == 1 and my().terms[1].amount == 600 and bank() == 30200, "$" .. bank()) my().terms = {} way.fast = true
  -- fixed deposits
  T.slide("Income tax", 0) T.choose("Bank looks at deposits", "Never") wipe() my().inToday, my().put.shares = 0, 0
  dial("invest", "terms", "From", "Account") dial("invest", "terms", "How much", "$10,000")
  for _, t in ipairs({{"3 days", 3, .004, "$10,120"}, {"7 days", 7, .006, "$10,428"}, {"14 days", 14, .009, "$11,336"}}) do
    dial("invest", "terms", "For how long", t[1]) T.purse(0, 30000) see()
    T.ok(t[1] .. ": what you will get", tap("invest", "terms", "Pay in", "no"):find("You get " .. t[4], 1, true) ~= nil and #my().terms == 0, item("invest", "terms", "Pay in").confirm)
    tap("invest", "terms", "Pay in") tick(4) T.ok(t[1] .. ": locked", #my().terms == 1 and bank() == 20000 and item("invest", "terms", "$10,000").right == t[1], bank() .. "")
    my().put.savings = 0 T.mark() day(t[2] - 1) T.ok(t[1] .. ": the day before", #my().terms == 1 and item("invest", "terms", "$10,000").right == "tomorrow", item("invest", "terms", "$10,000").right)
    day() T.ok(t[1] .. ": it is in your savings, and you get a letter", #my().terms == 0 and item("invest", "", "Savings").right == t[4] and letter("fixed deposit is ready"), item("invest", "", "Savings").right)
  end
  my().put.savings = 0 T.purse(0, 30000) see() tap("invest", "terms", "Pay in") tick(4) day(2)
  T.ok("taken out early: it asks", tap("invest", "terms", "$10,000", "no") == "Take it out now, without the interest?" and #my().terms == 1, "") tap("invest", "terms", "$10,000")
  T.ok("without the interest", #my().terms == 0 and my().put.savings == 10000, T.says("Savings"))
  for i = 1, 6 do my().terms[i] = {amount = 10, now = 10, days = 3, rate = 0} end grey("six at a time", "invest", "terms", "Pay in", "Six at a time")
end)

T.case("phone, Invest: shares", function()
  start(5000, 30000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 10)
  local rail = T.need("market").rail
  rail.price = 50 dial("invest", "stock:rail", "How much", "$1,000") dial("invest", "stock:rail", "From", "Wallet")
  T.ok("it asks", tap("invest", "stock:rail", "Buy", "no") == "Buy Palmline Rail for $1,000?" and T.purse() == 5000, "") tap("invest", "stock:rail", "Buy") see()
  T.ok("twenty shares at $50", T.purse() == 4000 and my().stock.rail.count == 20 and my().outToday == 0 and item("invest", "stock:rail", "Yours").right == "$1,000", item("invest", "stock:rail", "Yours").sub)
  rail.price = 75 T.ok("the price goes up", item("invest", "stock:rail", "Yours").right == "$1,500" and item("invest", "stock:rail", "Yours").tone == "good" and T.says("Invested") == "$1500", T.says("Invested"))
  tap("invest", "stock:rail", "Sell half") tick(4) T.ok("half of it to the account: no income", bank() == 30750 and my().stock.rail.count == 10 and my().stock.rail.paid == 500 and my().inToday == 0, "account $" .. bank())
  rail.price = 40 T.ok("and down", item("invest", "stock:rail", "Yours").tone == "bad" and item("invest", "stock:rail", "Sell all").right == "$400", item("invest", "stock:rail", "Sell all").right)
  T.fakeVh("bank_add", function() return false, "the bank is closed" end) T.mark() tap("invest", "stock:rail", "Sell all") T.ok("refused: they are still yours", my().stock.rail and my().stock.rail.count == 10 and my().stock.rail.paid == 500 and T.told("the bank is closed"), T.notices())
  mods().bank_add = nil T.fakeVh("bank_add", vh.bank_add) tap("invest", "stock:rail", "Sell all") tick(4) T.ok("all of it", bank() == 31150 and my().stock.rail == nil, "account $" .. bank())
  dial("invest", "stock:rail", "From", "Account") tap("invest", "stock:rail", "Buy") tick(4) T.ok("bought from the account", bank() == 30150 and my().stock.rail.count == 25 and my().outToday == 0, "account $" .. bank())
  local arrive, way = slow() tap("invest", "stock:rail", "Sell all") tick() arrive(400) tick(3)
  T.ok("$400 of 1,000 arrive: the shares for the rest are still yours", bank() == 30550 and math.abs(my().stock.rail.count - 15) < .001 and math.abs(my().stock.rail.paid - 600) < .01, my().stock.rail and my().stock.rail.count .. " shares" or "none") way.fast = true
  rail.price = 200 my().stock.rail = {count = 20000, paid = 100000} T.purse(4000, 1000) see()
  tap("invest", "stock:rail", "Sell all") tick(4) local left = my().stock.rail and my().stock.rail.count or 0
  T.near("more than the bank moves at once: no dollar is lost", bank() - 1000 + left * 200, 4000000, 1) T.near("and it moves what it can", bank(), 2001000, 1)
  -- the market
  luck(1) rail.price, rail.hist = 42, {42} T.need("trade")(1) T.ok("a good hour", rail.price > 42 and rail.price < 43 and #rail.hist == 2, string.format("$%.2f", rail.price))
  luck(0) rail.price = 42 T.need("trade")(1) T.ok("a bad hour", rail.price < 42 and rail.price > 41, string.format("$%.2f", rail.price))
  for _ = 1, 3 do T.need("trade")(48) end T.ok("two days are remembered, and it never falls to nothing", #rail.hist == 48 and rail.price >= 4.2, string.format("$%.2f, %d prices", rail.price, #rail.hist))
  T.ok("the page draws them", #item("invest", "stock:rail", "Trains").points == 48 and item("invest", "stock:rail", "Trains").tone == "bad", #item("invest", "stock:rail", "Trains").points .. " points")
  luck(.5) local n = #T.need("market").tech.hist T.need("market").tech.hist = {9} tick() w.minute = w.minute + 180 tick() T.ok("the game's clock moves the prices, an hour at a time", #T.need("market").tech.hist == 4, #T.need("market").tech.hist .. " prices")
end)

T.case("phone, Taxes", function()
  start(5000, 9000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 7) T.slide("Income tax", 10) my().cars = {A = "car", B = "car"}
  T.purse(7000) see() local _, words = T.phone("taxes", "")
  T.ok("what comes tomorrow", words:find("Income tax so far today; Due in 24 hours; $200; Income today; $2,000; Income tax; 10 %; Sales tax; On top of every purchase; 7 %; Road tax; A week, for each registered car; $24", 1, true) ~= nil, words)
  T.ok("nothing is due yet", words:find("Nothing is due.", 1, true) ~= nil, words)
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 70}) T.wait(100) day()
  _, words = T.phone("taxes", "") T.ok("only the taxes stand here", words:find("Leonida tax office; 10 % of $2000; $200", 1, true) ~= nil and words:find("Clinic", 1, true) == nil, words)
  T.ok("it asks", tap("taxes", "", "Leonida tax office", "no") == "Pay $200 from your account?" and owe() == 270, "$" .. owe())
  tap("taxes", "", "Leonida tax office") tick(4) T.ok("paid from the account", from("Leonida tax office") == 0 and owe() == 70 and bank() == 8800, "account $" .. bank())
  T.purse(6900) see() T.ok("the sales tax", T.purse() == 6893, "$" .. T.purse()) day()
  local c = item("taxes", "", "The last 2 days") T.ok("the last days", c.right == "$207" and #c.points == 2, c.right)
end)

T.case("phone, Licences", function()
  start(5000, 9000) T.choose("Lifestyle", "Nothing") T.toggle("Licence and papers are required", true)
  local _, words = T.phone("papers", "") T.ok("nobody has papers at first", words:find("Get your driving licence; none; Gun permit; none; Boating licence; none; Pilot licence; none; Vehicle papers; 0 cars", 1, true) ~= nil, words)
  grey("a test needs a car", "papers", "licence:car", "Take the test", "Sit in a car first")
  w.car = true T.ok("if the police stop you now", item("papers", "", "If the police stop you now").sub == "Missing: licence, registration, insurance", item("papers", "", "If the police stop you now").sub)
  w.ms = 12 T.ok("it asks, with the fee", tap("papers", "licence:car", "Take the test", "no") == "Start the test now? The fee is $48." and not T.need("test"), "") tap("papers", "licence:car", "Take the test") tick()
  T.ok("the test runs", T.need("test") ~= nil and owe() == 48 and item("papers", "licence:car", "Test running").right:find(" s, 1[23] [my]") ~= nil, item("papers", "licence:car", "Test running").right)
  T.need("test").way, T.need("test").till = 900, vh.ticks() T.mark() tick() T.wait(100)
  local c = item("papers", "", "Driving licence") T.ok("passed: the card is there, and a letter", my().licence and c.right == "valid" and c.fields[4][2] == "0 of 12" and letter("congratulations"), c.right .. "; " .. select(2, letter("")))
  my().suspended = 3 T.ok("suspended", item("papers", "", "Driving licence").right == "suspended, 3 days", item("papers", "", "Driving licence").right) my().suspended = 0
  -- the gun permit
  wipe() w.wanted = 1 grey("no permit with the police after you", "papers", "licence:gun", "Apply for it", "Not while the police are after you") w.wanted = 0
  T.emit("bill", {from = "Police", what = "a fine", amount = 50}) T.wait(100) grey("nor with open fines", "papers", "licence:gun", "Apply for it", "Pay your fines first") wipe()
  tap("papers", "licence:gun", "Apply for it", "no") T.ok("no: no fee", owe() == 0, "$" .. owe()) tap("papers", "licence:gun", "Apply for it")
  T.ok("$97, and a day to wait", owe() == 97 and item("papers", "licence:gun", "Gun permit").right == "being checked" and not my().since.gun, item("papers", "licence:gun", "Gun permit").right)
  T.mark() day() T.wait(100) T.ok("the next day it is granted", item("papers", "licence:gun", "Gun permit").right == "valid" and T.told("gun permit is granted"), T.notices())
  T.mark() T.set("nextSay", 0) tick(2) local _, e = T.sent("economy") T.ok("Police Supremacy hears of it", e.papers.gun == true, tostring(e.papers.gun))
  -- boat and aircraft
  wipe() grey("a car is no boat", "papers", "licence:boat", "Take the test", "This is no boat")
  w.boat, w.ms = true, 12 tap("papers", "licence:boat", "Take the test") T.ok("the boat's test: $60", owe() == 60 and T.need("test").kind == "boat", "$" .. owe())
  w.ms = 5 tick(3) T.need("test").way, T.need("test").till = 1190, 0 T.mark() tick() T.ok("1,195 m are not enough", not my().since.boat and T.told("not far enough"), T.notices())
  w.ms = 40 wipe() tap("papers", "licence:boat", "Take the test") T.mark() T.need("test").way, T.need("test").till = 1200, 0 tick() T.ok("passed, also faster than 70 mph", my().since.boat ~= nil and item("papers", "", "Boating licence").right == "valid", T.notices())
  w.boat, w.high, w.ms = false, 0, 50 wipe() tap("papers", "licence:pilot", "Take the test") T.mark() tick(3) T.ok("on the ground nothing counts: $400", owe() == 400 and T.need("test").way == 0, T.need("test").way .. " m")
  w.high = 60 tick(3) T.ok("in the air it does", T.need("test").way == 150, T.need("test").way .. " m") T.need("test").way, T.need("test").till = 5000, 0 tick() T.ok("a pilot now", my().since.pilot ~= nil, T.notices())
  -- stopped without them
  local function star() wipe() T.mark() T.set("papersFine", -1) T.emit("wanted_changed", {was = 0, level = 1}) T.wait(100) return from("Police") end
  T.ok("in the air with the licence: no fine", star() == 0, "$" .. owe()) my().since.pilot = nil T.ok("without it $300", star() == 300, "$" .. owe())
  w.high, w.boat = 0, true my().since.boat = nil T.ok("on the water the same", star() == 300 and T.told("no boating licence"), T.notices())
  local function said() T.mark() T.set("nextSay", 0) tick(2) return select(2, T.sent("economy")).papers end
  local p = said() T.ok("an officer hears: a boat, not allowed", p.kind == "boat" and p.allowed == false and p.licence == true, tostring(p.kind) .. " " .. tostring(p.allowed))
  T.ok("the wallet says the same: only the licence is missing", item("papers", "", "If the police stop you now").sub == "Missing: licence", item("papers", "", "If the police stop you now").sub)
  my().since.boat, my().licence = 1, false p = said() T.ok("with the boat's licence, without one for cars: allowed", p.allowed == true and p.licence == false) w.boat = false
  p = said() T.ok("in a car not", p.kind == "car" and p.allowed == false)
  w.cab = true T.ok("in the back of a cab nobody asks you for a licence", star() == 0, "$" .. owe()) w.cab = false T.ok("at the wheel they do", star() == 550, "$" .. owe())
  my().licence = true wipe()
  -- vehicle papers
  T.ok("registering asks", tap("papers", "cars", "Register this car", "no") == "Register the car you sit in for $85?" and owe() == 0, "") tap("papers", "cars", "Register this car")
  T.ok("registered", owe() == 85 and item("papers", "cars", "Registration").sub == "Test car" and item("papers", "cars", "Registration").right == "not insured" and item("papers", "", "Vehicle papers").right == "1 car", item("papers", "cars", "Registration").right)
  tap("papers", "cars", "Car insurance") T.ok("all in order", item("papers", "", "If the police stop you now").sub == "Everything is in order", item("papers", "", "If the police stop you now").sub)
  tap("papers", "cars", "Take this car off the register") T.ok("off again", next(my().cars) == nil, item("papers", "", "Vehicle papers").right)
  w.car = nil _, words = T.phone("papers", "cars") T.ok("on foot", words:find("Sit in a car to register it.", 1, true) ~= nil, words)
end)

T.case("the office in the browser, the number on the bank's sign", function()
  start() T.choose("Lifestyle", "Nothing")
  T.mark() T.emit("web_ask", {}) T.wait(100) local n, site = T.sent("web_site")
  T.ok("tests, permits, registration", n == 1 and site.name == "Motor vehicle office" and #site.items == 6 and site.items[2].right == "$48" and site.items[3].right == "$97" and site.items[6].right == "$85", n .. " sites")
  local to T.fakeVh("phone_open", function(app, path) to = app .. "/" .. path return true end)
  T.emit("web_do", {from = "economy", act = "gun"}) T.wait(100) T.ok("it leads to the app", to == "papers/licence:gun", tostring(to))
  T.emit("web_do", {from = "economy", act = "cars"}) T.wait(100) T.ok("and to the vehicle papers", to == "papers/cars", tostring(to))
  to = nil T.emit("web_do", {from = "home", act = "gun"}) T.wait(100) T.ok("another site is not ours", to == nil, tostring(to))
  local sign T.fakeVh("phone_badge", function(app, count) sign = app .. " " .. count end)
  T.press("Test: a bill of $25") T.ok("one open bill", sign == "bank 1", tostring(sign)) T.press("Pay what I can now") T.ok("none", sign == "bank 0", tostring(sign))
end)

-- ---------------------------------------------------------------- what came with 0.5 (more.lua)
local function more() return T.need("M") end
local function income(kind, sum, name, what) T.emit("income", {from = name or "taxi", what = what or "a fare", sum = sum, kind = kind}) T.wait(60) end
local function src(kind) return my().src[kind] end
local function told_econ() T.mark() T.need("say")() T.wait(60) return select(2, T.sent("economy")) end
local function calm_world()                                  -- nobody came for a while, nothing of the story runs
  long_ago() T.fakeVh("mission", function() return false end) T.fakeVh("paused", function() return false end)
end

T.case("the money balance: what a day costs and what work pays", function()
  start(5000, 0)
  local e = told_econ()
  T.ok("as before: nothing is weighed", e.pay == 1 and e.cost == 1 and e.pays == nil and e.shops == 1 and e.balance == 1, string.format("pay %s, cost %s", e.pay, e.cost))
  T.choose("Money balance", "Balanced")
  for _, l in ipairs({{"Drifter", 400}, {"Modest", 2000}, {"Comfortable", 4500}, {"Luxury", 14000}}) do
    T.choose("Lifestyle", l[1]) wipe() day()
    T.near("balanced, " .. l[1] .. ": about $" .. l[2] .. " a day", owe(), l[2], l[2] * .03)
  end
  T.choose("Lifestyle", "Modest") wipe() day() T.ok("rent every day, named a month", from("Landlord") == 1200 and my().bills[2].what == "rent, one month", my().bills[2].what .. " $" .. from("Landlord"))
  T.toggle("Dearer the richer I am", true) T.purse(5000, 1000000) wipe() day() T.ok("being rich makes it no dearer here", from("Landlord") == 1200, "$" .. from("Landlord")) T.toggle("Dearer the richer I am", false)
  wipe() my().insured = true day() T.ok("health insurance: $45 a day", from("Health insurance") == 45, "$" .. from("Health insurance")) my().insured = false
  e = told_econ()
  T.ok("the event: half the pay for whoever only knows one factor", e.pay == .5 and e.cost == 1.5 and e.shops == 6 and e.balance == 2, "pay " .. e.pay .. ", cost " .. e.cost)
  local hour = more().HOUR
  for id, h in pairs(hour) do T.near(id .. ": $4,000 an hour at first", h[1] * e.pays[id], 4000, 20) end
  T.emit("work", {reliability = 80, ranks = {taxi = 5, courier = 3, ["police-duty"] = 5}}) T.wait(60) e = told_econ()
  T.near("the highest rank in the cab: $11,000, its own raises included", hour.taxi[5] * e.pays.taxi, 11000, 40)
  T.near("the police: its own raises included", hour["police-duty"][5] * e.pays["police-duty"], 11000, 40)
  T.near("half way up: $7,500", hour.courier[3] * e.pays.courier, 7500, 40)
  T.choose("Money balance", "Strict") wipe() day() e = told_econ()
  T.near("strict: a third less pay", hour["city-jobs"][1] * e.pays["city-jobs"], 2800, 20) T.near("and a day costs half as much again", owe(), 3000, 60)
  T.value("factors, strict", string.format("taxi %.3f, courier %.3f, police %.3f, city jobs %.3f", e.pays.taxi, e.pays.courier, e.pays["police-duty"], e.pays["city-jobs"]))
  T.choose("Money balance", "As before") wipe() my().days = 0 day() T.ok("and back: as it was", owe() == 25, "$" .. owe())
end)

T.case("where the money came from", function()
  start(1000, 5000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 10)
  local function earn(kind, sum, name) income(kind, sum, name) T.purse(T.purse() + sum) see() end
  earn("wage", 200) earn("sale", 100, "car-trade") earn("dirty", 300, "backroom") T.purse(T.purse() + 50) see()
  T.ok("each by its kind, the rest unexplained", src("wage") == 200 and src("sale") == 100 and src("dirty") == 300 and src("none") == 50 and my().inToday == 650, T.says("Where it came from"))
  T.ok("taxed: wages in full, a sale by half, nothing under the table", more().taxable() == 300, "$" .. more().taxable() .. " of $" .. my().inToday)
  local _, words = T.phone("bank", "house") T.ok("the household shows it", words:find("Wages; $200", 1, true) ~= nil and words:find("Unexplained; $50", 1, true) ~= nil, words)
  income("wage", 80) T.purse(T.purse() + 30) see() T.purse(T.purse() + 50) see()
  T.ok("one wage that comes in two parts", src("wage") == 280, "$" .. src("wage"))
  income("prize", 500) T.set("told", {}, "=more") T.purse(T.purse() + 500) see() T.ok("told, but far too late: unexplained", src("prize") == 0 and src("none") == 550, "$" .. src("none"))
  local d local ear = vh.on("docs", function(_, v) if v.from == "economy.slips" then d = v end end) T.emit("docs_ask", {}) T.wait(120) vh.off(ear)
  T.ok("a payslip in Documents", d ~= nil and d.list[1] ~= nil and d.list[1].name == "Payslip: Downtown Cab" and d.list[1].sub:find("$280", 1, true) ~= nil, d and d.list[1] and d.list[1].name .. ", " .. d.list[1].sub or "none")
  day() T.ok("the tax of the day", from("Leonida tax office") == math.floor((380 + 50 + 550) * .1 - 5 + .5) or from("Leonida tax office") == 88, "$" .. from("Leonida tax office"))
  T.ok("a new day begins at nothing", src("wage") == 0 and my().proof[1] == 380 and my().srcWas.dirty == 300, "clean money of the day before: $" .. my().proof[1])
  T.emit("income", {from = "car-trade", what = "a car", sum = 1000, kind = "sale", cost = 800}) T.wait(60) T.purse(T.purse() + 1000) see() T.ok("a dealer says what it had cost: only the profit is taxed", more().taxable() == 200, "$" .. more().taxable())
  T.emit("job_over", {from = "taxi", id = "fare", title = "A fare", pay = 200, good = true, stars = 5, minutes = 4}) T.wait(60)
  T.ok("what a job brings in an hour", T.says("Best job so far"):find("$3,000 an hour", 1, true) ~= nil, T.says("Best job so far"))
end)

T.case("the rule book of Hardcore", function()
  start(1000, 5000) T.choose("Money balance", "Balanced") T.choose("Lifestyle", "Luxury") T.slide("Price level", 200) T.choose("Bank looks at deposits", "Normal")
  local cfg = T.need("cfg")
  local function rows() return (T.row("Price level").value - 1) * 25 + 25 .. " " .. T.row("Bank looks at deposits").value .. " " .. T.row("Lifestyle").value end      -- a slider answers with the number of its step
  T.emit("rules", {step = 3, parts = {economy = false, needs = true}}) T.wait(150) T.ok("left out in the book: nothing changes", rows() == "200 2 5", rows())
  for step, want in ipairs({"100 1 2", "100 2 3", "125 2 3", "150 3 3"}) do
    T.emit("rules", {step = step, parts = {economy = true}}) T.wait(150)
    T.ok("step " .. step .. ": the rows show it, and it counts", rows() == want and cfg.level .. " " .. cfg.watch .. " " .. cfg.life == want, rows())
  end
  local kept = vh.store.get("economy.cfg.level", nil) or vh.store.get("cfg.level", nil) T.ok("kept for the next start", kept == 150, tostring(kept))
  T.ok("the money balance stays yours", cfg.balance == 2 and T.row("Money balance").value == 2, tostring(cfg.balance))
  T.emit("rules", {step = 7}) T.emit("rules", {}) T.emit("rules", "x") T.wait(150) T.ok("no step of ours: nothing changes", rows() == "150 3 3", rows())
  T.slide("Price level", 75) T.ok("each can be changed afterwards", cfg.level == 75, tostring(cfg.level))
end)

T.case("the bank and money it can explain", function()
  start(20000, 5000) T.choose("Bank looks at deposits", "Normal") T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 0)
  income("wage", 12000) T.purse(20000, 17000) see() T.ok("$12,000 of wages straight into the account: nobody asks", my().suspicion == 0, "suspicion " .. my().suspicion)
  T.purse(20000, 29000) see() T.ok("the same without a word: reported", my().suspicion >= 40, "suspicion " .. my().suspicion)
  my().suspicion, my().deposits = 0, {}
  T.purse(8000, 29000) see() income("wage", 11000) T.purse(19000, 29000) see() T.ok("a wage in the wallet is remembered", my().clean == 11000, "$" .. my().clean)
  T.purse(8000, 40000) see() T.ok("carried to the bank: explained", my().suspicion == 0 and my().clean == 0, "suspicion " .. my().suspicion)
  income("dirty", 11000) T.purse(19000, 40000) see() T.purse(8000, 51000) see() T.ok("money from the back room is not", my().suspicion >= 40, "suspicion " .. my().suspicion)
end)

T.case("freeing a frozen account", function()
  local function frozen(clean)
    start(5000, 50000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.toggle("A freeze takes your bank balance", true) T.fake("CLOCK::GET_CLOCK_YEAR", 0)
    my().src.wage = clean T.press("Test: freeze the account") tick(8)
  end
  local function all() return bank() + my().held end
  frozen(9000) T.ok("the bank holds it", my().held == 49999 and my().frozen == 3, "$" .. my().held)
  local _, words = T.phone("bank", "frozen") T.ok("the page: what they ask, what you can show", words:find("$10,000", 1, true) ~= nil and words:find("What you can explain; $9,000", 1, true) ~= nil, words)
  T.shot("frozen account")
  tap("bank", "frozen", "Show your papers") tick(8) T.ok("nine tenths explained: free at once, to the dollar", my().frozen == 0 and bank() == 50000 and my().held == 0, "$" .. bank())
  frozen(4000) tap("bank", "frozen", "Show your papers") T.ok("two fifths: two days in place of three", my().frozen == 2 and my().held == 49999, my().frozen .. " days")
  grey("they listen once", "bank", "frozen", "Show your papers", "They have heard your side")
  day(2) tick(8) T.ok("and it ends", bank() == 50000 and my().held == 0, "$" .. bank())
  frozen(0) luck(.2) tap("bank", "frozen", "Tell them a story") tick(8) T.ok("a story they believe", my().frozen == 0 and bank() == 50000, "$" .. bank())
  frozen(0) luck(.9) T.mark() tap("bank", "frozen", "Tell them a story") T.wait(60)
  local n, o = T.sent("offence") T.ok("a story they do not believe: two days longer, and in the record", my().frozen == 5 and my().score == 580 and n == 1 and o.grade == 1 and o.from == "economy", my().frozen .. " days, " .. n .. " entries")
  frozen(0) T.purse(5000, 1) tap("bank", "frozen", "Send a lawyer") T.ok("a lawyer: 2 % of it, at least $800", T.purse() == 3201 and my().asked.lawyer == 4, "paid $" .. 5000 - T.purse())
  crash() T.ok("remembered over a load", my().asked.lawyer == 4 and my().held == 49999, "held $" .. my().held)
  T.set("minutes", 0) tick() for i = 1, 4 do w.minute = w.minute + 60 tick() if i == 3 then T.ok("three hours: not yet", my().frozen == 3, my().frozen .. " days") end end
  tick(8) T.ok("four hours of the clock: free, nothing lost", my().frozen == 0 and bank() == 50000 and my().held == 0, "$" .. all())
  frozen(0) T.purse(100, 1) tap("bank", "frozen", "Send a lawyer") T.ok("without the cash it is a bill", from("Lawyer") > 0 and T.purse() == 100, "$" .. from("Lawyer"))
  T.press("End the investigation now") tick(8)
end)

T.case("money at a glance: where from, what for, an hour of work, goals", function()
  start(10000, 0) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 0) T.choose("Money balance", "Balanced")
  local G = more().G
  local function went(sum, from, kind) if from then T.emit("expense", {from = from, what = "something", sum = sum, kind = kind}) T.wait(60) end T.purse(T.purse() - sum) see() end
  income("wage", 400, "taxi") T.purse(T.purse() + 400) see() income("prize", 1000, "street-race") T.purse(T.purse() + 1000) see()
  went(120, "needs") went(80, "night-out") went(300, "business") went(50)
  T.emit("bill", {from = "Landlord", what = "rent", amount = 200}) T.wait(60) T.press("Pay what I can now") see()
  local inn, a = G.list("inn", 1, 1) local out, b = G.list("out", 1, 1)
  T.ok("in: each by where it came from", a == 1400 and inn[1][1] == "street-race" and inn[2][1] == "taxi" and inn[2][2] == 400, "$" .. a)
  local by = {} for _, x in ipairs(out) do by[x[1]] = x[2] end
  T.ok("out: each by what it was for", by.food == 120 and by.fun == 80 and by.firm == 300 and by.living == 200, "food " .. tostring(by.food) .. ", living " .. tostring(by.living))
  T.ok("what nobody told of is shopping", by.shop == 50 and b == 750, "$" .. tostring(by.shop) .. " of $" .. b)
  T.ok("not measured yet: the first jobs of the balance", G.rate() == 4000 and G.hours(8000) == "about 2 hours of work", G.hours(8000))
  T.emit("job_over", {from = "taxi", id = "fare", title = "A fare", pay = 3000, good = true, stars = 5, minutes = 30}) T.wait(60)
  T.emit("job_over", {from = "courier", id = "run", title = "A run", pay = 1000, good = true, stars = 5, minutes = 15}) T.wait(60)
  local jobs = G.jobs() T.ok("an hour of each job, the best first", #jobs == 2 and jobs[1][1] == "taxi" and jobs[1][2] // 1 == 6000 and (jobs[2][2] + .5) // 1 == 4000, "")
  T.near("and of all together", G.rate(), 5333, 1)
  local ear = vh.on("money_goal_ask", function() vh.emit("money_goal", {from = "home", text = "A room in Little Havana", sum = 32000}) end) T.later(function() vh.off(ear) end)
  T.set("askAt", -1e9, "=glance") T.phone("bank", "glance") T.till(3000, function() return select(2, T.phone("bank", "glance")):find("hours of work to go", 1, true) ~= nil end)      -- asked, told, written
  local _, words = T.phone("bank", "glance")
  T.ok("the page: the goal in hours of your own work", words:find("A room in Little Havana", 1, true) ~= nil and words:find("hours of work to go", 1, true) ~= nil, words)
  T.ok("the page: from where, for what", words:find("Race office; $1,000", 1, true) ~= nil and words:find("Food and drink; $120", 1, true) ~= nil, "")
  day() local _, now = G.list("inn", 1, 1) local _, all = G.list("inn", 1, 7) T.ok("a new day begins at nothing, the week remembers", now == 0 and all == 1400, "$" .. all)
  crash() local _, again = more().G.list("inn", 1, 7) T.ok("and it is saved", again == 1400 and #more().G.jobs() == 2, "$" .. again)
  T.shot("money at a glance")
end)

T.case("the budget: a gentle word, no more", function()
  start(10000, 0) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 0)
  local G = more().G
  local function shop(sum) T.purse(T.purse() - sum) see() T.set("nextLook", 0, "=glance") tick(2) end
  T.mark() shop(900) T.ok("no budget: no word", not T.told("budget"), T.notices())
  day() dial("bank", "glance", "To spend in a day", "$500")
  T.mark() shop(300) T.ok("$300 of $500: nothing yet", not T.told("budget"), T.notices())
  shop(120) T.ok("four fifths: a word", T.told("Four fifths of your budget"), T.notices())
  T.mark() shop(10) T.ok("only once", not T.told("budget"), T.notices())
  shop(100) T.ok("used up: one more", T.told("used up"), T.notices())
  T.mark() T.emit("expense", {from = "home", what = "a home", sum = 3000}) T.wait(60) shop(3000) T.ok("a home is no shopping", G.spent() == 530, "$" .. G.spent())
  my().score = 600 my().look.row = 6 day() local plain = my().score T.ok("over it: the row starts again", my().look.row == 0 and plain < 605, "score " .. plain)
  my().score = 600 my().look.row = 6 day() T.ok("seven days within it: ten points", my().score == plain + 10 and my().look.row == 0, "score " .. my().score)
end)

T.case("several trades in a day, and the letter of the week", function()
  start(1000, 20000) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) T.slide("Income tax", 0) T.choose("Money balance", "Balanced")
  local G = more().G
  local function work(who, sum) income("wage", sum, who) T.purse(T.purse() + sum) see() T.emit("job_over", {from = who, id = "x", title = "x", pay = sum, good = true, stars = 5, minutes = 10}) T.wait(60) end
  work("taxi", 2000) T.ok("one trade: nothing", G.bonus() == 0, "$" .. G.bonus())
  work("taxi", 1000) T.ok("the same again: nothing", G.bonus() == 0, "$" .. G.bonus())
  work("courier", 1000) T.ok("the second one: 5 % of the day's wages", G.bonus() == 200, "$" .. G.bonus())
  work("harbour", 1000) work("work", 1000) work("city-jobs", 1000) T.ok("three further ones count, not four", G.trades() == 5 and G.bonus() == 1000, "$" .. G.bonus())
  work("police-duty", 5000) T.ok("$1,000 at most", G.bonus() == 1000, "$" .. G.bonus())
  my().days = 6 T.mark() day() T.set("nextTry", 0, "=glance") tick(4)
  T.ok("it comes into the account at the end of the day, once", bank() == 21000 and my().look.due == 0, "account $" .. bank())
  T.ok("a letter on the seventh day", letter("your week"), select(2, letter("your week")))
  T.toggle("A letter about my week", false) my().days = 13 local n = T.sent("mail") day() T.ok("switched off: no letter", not letter("your week") or T.sent("mail") == n, "")
  work("taxi", 1000) work("courier", 1000) T.toggle("A bonus for several trades in a day", false) T.ok("switched off: no bonus", G.bonus() == 0, "") T.toggle("A bonus for several trades in a day", true)
  T.choose("Money balance", "As before") T.ok("as before: none either", G.bonus() == 0, "$" .. G.bonus())
end)

T.case("interest is for days that were lived", function()
  start(0, 1000000) T.choose("Lifestyle", "Nothing") T.slide("Income tax", 0)
  my().put.savings, my().terms = 100000, {{amount = 10000, now = 10000, days = 2, rate = .01, no = 1}}
  lived(0) T.press("Test: a day passes") T.ok("a day slept away: no interest, and the deposit waits", my().put.savings == 100000 and my().terms[1].days == 2 and my().terms[1].now == 10000, T.says("Savings"))
  lived(1200) T.press("Test: a day passes") T.near("twenty minutes: half of it", my().put.savings, 100100, .5) T.ok("the deposit waits for the other half", my().terms[1].days == 2, "")
  lived(1200) T.press("Test: a day passes") T.ok("there it is: a whole day", my().terms[1].days == 1 and my().terms[1].now == 10100, "$" .. my().terms[1].now)
  lived() T.press("Test: a day passes") T.press("Test: a day passes") T.near("the button twice: only once", my().put.savings, 100100 * 1.001 * 1.002 + 10201, 2)
end)

T.case("the household: a goal, and something put aside", function()
  start(1000, 30000) T.choose("Lifestyle", "Modest") T.choose("Money balance", "Balanced") T.slide("Income tax", 10)
  local function goal(text, want) for _ = 1, 10 do if item("bank", "house", text).right == want then return true end item("bank", "house", text).on(1) end end
  T.ok("what a day costs", item("bank", "house", "What a day costs").right == "$2,000", item("bank", "house", "What a day costs").right)
  T.ok("a goal of $5,000 and a tenth a day", goal("The goal", "$5,000") and goal("Put aside each day", "10 %"), item("bank", "house", "Put aside each day").right)
  my().inToday, my().put.savings = 6000, 4500 T.mark() day() see()
  T.ok("$600 of the day's $6,000 go into the savings", math.floor(my().put.savings) == 5109 and bank() == 29400, "savings $" .. my().put.savings // 1 .. ", account $" .. bank())
  T.mark() day() T.ok("the goal is reached: one letter", my().goalDone and T.told("have reached $5,000"), T.notices()) T.mark() day() T.ok("only once", not T.told("have reached"), T.notices())
  T.purse(1000, 10) my().inToday = 5000 day() T.ok("nothing in the account: nothing is put aside", my().sent == nil, "")
end)

T.case("the tax return", function()
  start(1000, 20000) T.choose("Lifestyle", "Nothing") T.slide("Income tax", 10) T.fake("CLOCK::GET_CLOCK_YEAR", 0)
  local function week() my().days, my().ret, my().audit = 7, nil, nil my().week = {tax = 1000, way = 400000, goods = 2000, open = 0} T.mark() day() T.wait(60) wipe() end
  w.car, w.ms = true, 20 local was = my().week.way tick(3) T.near("the logbook counts metres at the wheel", my().week.way - was, 60, 1) w.car = nil
  week() T.ok("once a week a letter and a date", my().ret ~= nil and T.sent("date_add") == 1 and letter("your tax return"), select(2, letter("")))
  T.ok("400 km at the wheel and $2,000 of goods: $217 back", more().refund(false) == 217, "$" .. more().refund(false))
  T.set("record", {open = 0}, "=more")
  tap("taxes", "return", "File it as it is") see() T.ok("into the account, no income", bank() == 20217 and my().ret == nil and my().inToday == 0, "$" .. bank())
  week() luck(.9) tap("taxes", "return", "Round it up") see() T.ok("rounded up: $543, and nobody looked", bank() == 20760 and my().audit == nil, "$" .. bank())
  week() luck(.1) tap("taxes", "return", "Round it up") see() T.ok("the third time somebody does", my().audit ~= nil and my().audit.sum == 543, "$" .. bank())
  T.mark() day() T.wait(60) local n, o = T.sent("offence")
  T.ok("the next day: back with half on top, and in the record", from("Leonida tax office") == 814 and n == 1 and o.grade == 2, "$" .. from("Leonida tax office"))
  T.emit("expense", {from = "business", what = "goods", sum = 180}) T.wait(60) T.ok("a business tells what its goods cost", my().week.goods == 180, "$" .. my().week.goods)
  -- the logbook of the part dashboard says which drives were work
  local function drive(metres) my().week.way, my().week.open = my().week.way + metres, my().week.open + metres end
  my().week = {tax = 1000, way = 0, goods = 0, open = 0} drive(5000) T.emit("trip", {from = "A", to = "B", metres = 5010, seconds = 300, car = "1", total = 5010}) T.wait(60) T.ok("a trip without the word work (an older dashboard): every drive counts, as before", my().week.way == 5000 and not my().week.told, my().week.way .. " m")
  T.emit("trip", {metres = 5010, seconds = 300, work = false}) T.wait(60) T.ok("a private drive does not count", my().week.way == 0 and my().week.told == true, my().week.way .. " m") drive(3000) T.emit("trip", {metres = 3020, seconds = 200, work = true}) T.wait(60) T.ok("one for work does", my().week.way == 3020 and my().week.open == 0, my().week.way .. " m")
  drive(700) T.emit("trip", {metres = "x", work = true}) T.emit("trip", {metres = -5, work = false}) T.emit("trip", 7) T.wait(60) T.ok("nonsense changes nothing", my().week.way == 3720, my().week.way .. " m")
  my().days, my().ret = 7, nil day() T.ok("a drive that still runs goes into the next week", my().ret ~= nil and my().ret.way == 3020 and my().week.way == 700 and my().week.open == 700, my().ret and my().ret.way .. " m, " .. my().week.way .. " m") T.emit("trip", {metres = 900, work = false}) T.wait(60) T.ok("and is private there", my().week.way == 0, my().week.way .. " m")
  my().ret = {tax = 10, way = 0, goods = 0, day = my().days - 7} day() T.ok("after a week it is too late", my().ret == nil, "")
end)

T.case("a claim to the car insurance", function()
  start(1000, 5000) calm_world() local ped = vh.native("PLAYER::PLAYER_PED_ID") local health = 1000
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return health end) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", 1000)
  T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fakeVh("nearby_people", function() return {} end)
  w.car = true T.ok("not insured", more().claimWhy() == "You have no car insurance", tostring(more().claimWhy()))
  my().carInsured = true my().cars[T.need("carKey")(ped)] = "Test car" my().days = 5
  T.ok("hardly a scratch", more().claimWhy() == "There is hardly a scratch", tostring(more().claimWhy()))
  health = 0 T.press("Report a damage to the car insurance") T.till(20000, function() return T.panel() end) T.shot("the expert")
  T.ok("the expert makes an offer: $5,000 by the damage, less $250", T.panel() ~= nil and T.told("$2,750"), T.notices())
  luck(.4) T.answer("more") T.wait(60) T.ok("asked for more: 15 % on top", T.told("$3,162"), T.notices()) T.answer("yes") see()
  T.ok("into the account, and the premium goes up", bank() == 8162 and my().claims == 1 and more().premium() == 50 and my().inToday == 0, "$" .. bank() .. ", premium $" .. more().premium())
  T.ok("not again at once", more().claimWhy() == "One claim in two days", tostring(more().claimWhy()))
  my().days = 9 T.ok("four days in bed are not two days of play", more().claimWhy() == "One claim in two days", tostring(more().claimWhy())) T.set("claimLived", 4800, "=more") T.ok("after 80 minutes of play", more().claimWhy() == nil, "")
  T.choose("Money balance", "Balanced") T.till(8000, function() return T.need("S", "=more").cost(100) == 150 end) T.press("Report a damage to the car insurance") local c = T.get("claim", "=more") T.ok("balanced: a second claim brings a fifth less", c and c.sum == 3400, c and "$" .. c.sum) T.set("claim", nil, "=more") T.choose("Money balance", "As before")
  my().days = 13 day() T.ok("week by week it goes down again", my().claims == 0, my().claims .. " claims")
end)

T.case("the insurance doubts your reports", function()
  start(1000, 5000) calm_world() local ped = vh.native("PLAYER::PLAYER_PED_ID") local W = more().W
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", 0) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", 1000) T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fakeVh("nearby_people", function() return {} end)
  local after, wait = vh.after, vh.wait T.fakeVh("after", function(ms, fn) return after(ms >= 8000 and ms // 20 or ms, fn) end) T.fakeVh("wait", function(ms) return wait(ms and ms >= 1500 and ms // 20 or ms) end)      -- the way of the expert
  w.car = true my().carInsured = true local key = T.need("carKey")(ped) my().cars[key] = "Test car" my().days = 20
  local function hit(o) local v = {from = "city-traffic", fault = "own", sum = 300} for k, x in pairs(o or {}) do v[k] = x end T.emit("car_claim", v) T.wait(60) end
  hit() T.ok("one report: 25, nobody asks", W.now() == 25 and W.would(nil) == 50, W.now()) my().doubt.n = 0 my().doubt.day = nil
  hit({fault = "other"}) T.ok("not your fault: nothing", W.now() == 0) hit({car = key, slow = true}) T.ok("slow: 35", W.now() == 35, W.now())
  T.ok("the same car again: 40; after ten days not", W.would(key) == 75 and W.would("X") == 60) my().days = 30 T.ok("the tenth day still counts", W.would(key) == 75) my().days = 31 T.ok("the eleventh not", W.would(key) == 60)
  my().days = 24 W.day() T.ok("four quiet days: nothing yet", W.now() == 35) my().days = 25 W.day() T.ok("five: 15 less", W.now() == 20) my().days = 26 W.day() T.ok("the sixth: nothing", W.now() == 20) my().days = 30 W.day() W.day() T.ok("never under 0", W.now() == 0)
  local function report(n) T.wait(60) if T.panel() then T.answer() end my().doubt.n, my().doubt.day, my().doubt.car, my().hitDay, my().claimDay = n, nil, nil, nil, -99 T.set("claimLived", 4800, "=more") T.set("claim", nil, "=more") T.mark() T.press("Report a damage to the car insurance") T.till(20000, function() return T.panel() end) return T.panel() and T.panel().text or "" end
  T.ok("15 before it makes 40: no question", report(15):find("I make it", 1, true) ~= nil) T.answer("no") T.ok("16 makes 41: they ask", report(16):find("Did it really happen", 1, true) ~= nil, T.panel() and T.panel().text) T.shot("doubt")
  local was = bank() T.answer("truth") T.wait(60) T.ok("the truth: no money, half the doubt", bank() == was and W.now() == 8 and T.told("Thank you for being honest"), W.now())
  report(40) T.answer("back") T.wait(60) T.ok("taken back: nothing changes", W.now() == 40 and T.told("withdrawn") and my().carInsured)
  local env = T.need("_ENV", "=more") local plain, random = env.math, env.math.random T.later(function() env.math = plain end)
  local roll = 66 env.math = setmetatable({random = function(a, b) if a == 100 and not b then return roll end if not a then return random() end return b and random(a, b) or random(a) end}, {__index = plain})
  report(40) T.answer("stick") T.wait(60) T.ok("65 of 100, and the dice say 66: they believe it", T.panel() ~= nil and T.panel().text:find("I make it", 1, true) ~= nil) T.answer("yes") see() T.ok("paid", bank() > was and W.now() == 65, W.now())
  local paid = 0 for _, p in ipairs(my().doubt.paid) do if my().days - p.day <= 10 then paid = paid + p.sum end end roll = 65 wipe() report(40) T.answer("stick") T.wait(60)
  local k, o = T.sent("offence") T.ok("65: found out, the money comes back as a bill", paid > 0 and from("Car insurance") == paid and k == 1 and o.key == "insurance_fraud" and o.grade == 2, "$" .. from("Car insurance") .. " of " .. paid)
  T.ok("no policy, and none for a week", not my().carInsured and W.barred() == 7) T.mark() T.press("Car insurance: take out or cancel") T.ok("they say no", not my().carInsured and T.told("not for another 7 days"), T.notices()) T.ok("the phone too", item("bank", "insurance", "Car insurance").why ~= nil)
  my().days = my().days + 6 W.day() T.ok("the sixth day: not yet", W.barred() == 1) my().days = my().days + 1 W.day() T.press("Car insurance: take out or cancel") T.ok("the seventh: they take you again", W.barred() == nil and my().carInsured)
  local kept = vh.json and vh.json.decode(vh.json.encode(my())) if kept then kept.doubt.n = 33 load(kept) T.ok("a save keeps it", W.now() == 33, W.now()) kept.doubt = nil load(kept) T.ok("an older save begins with nothing", W.now() == 0 and #my().doubt.paid == 0) end
end)

T.case("an accident City traffic tells the insurer about", function()
  start(1000, 5000) calm_world() local ped = vh.native("PLAYER::PLAYER_PED_ID") my().days = 9
  local function hit(fault, sum) T.mark() T.emit("car_claim", {from = "city-traffic", fault = fault, sum = sum}) T.wait(60) end
  hit("own", 210) T.ok("no insurance: nothing to count", my().claims == 0 and T.sent("mail") == 0, my().claims)
  my().carInsured = true hit("other", 210) T.ok("not your fault: the premium stays", my().claims == 0 and more().premium() == 40 and T.sent("mail") == 0, "$" .. more().premium())
  hit("own", 0) T.ok("nothing was paid: nothing counts", my().claims == 0, my().claims)
  hit("own", 210) local _, m = T.sent("mail")
  T.ok("your fault: a quarter more, and a letter", my().claims == 1 and more().premium() == 50 and m and m.sender == "Car insurance" and m.text:find("$50 a week", 1, true) ~= nil, m and m.text or "no letter")
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", 0) T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", 0) T.fake("ENTITY::DOES_ENTITY_EXIST", true) T.fakeVh("nearby_people", function() return {} end)
  w.car = true my().cars[T.need("carKey")(ped)] = "Test car" T.set("claimLived", 4800, "=more")
  T.press("Report a damage to the car insurance") T.till(20000, function() return T.panel() end) T.answer("yes") see()
  T.ok("your own car on the same day belongs to the same accident", my().claims == 1 and T.told("your premium stays"), my().claims .. "; " .. T.notices())
  T.emit("driving_style", {from = "traffic-law", score = 85, minutes = 200}) T.wait(60)
  T.near("who drives well pays 15 % less", more().premium(), 42.5, .01) T.ok("the app says so", item("bank", "insurance", "You drive carefully") ~= nil)
  T.emit("driving_style", {from = "traffic-law", score = 60, minutes = 200}) T.wait(60) T.ok("no more when that is over", more().premium() == 50, "$" .. more().premium())
  my().days = 13 T.mark() day() T.wait(60) T.ok("a week takes it off again, with a letter", my().claims == 0 and letter("good news"), my().claims .. " claims")
end)
T.case("which cars the policy covers, for the others", function()
  start() local key = T.need("carKey")(vh.native("PLAYER::PLAYER_PED_ID")) my().cars[key] = "Test car" T.toggle("Licence and papers are required", true)
  local function say() T.mark() T.need("say")() T.wait(60) return (select(2, T.sent("economy"))) end
  local e = say() T.ok("no policy: none", e.insured.car == false and next(e.insured.cars) == nil and e.insured.every == nil)
  my().carInsured = true e = say() T.ok("on foot: the papers say no, the policy names the car", e.papers.insured == false and e.insured.car == true and e.insured.cars[key] == true, tostring(e.papers.insured))
  T.toggle("Licence and papers are required", false) e = say() T.ok("nobody asks for papers: every car", e.insured.every == true)
end)

T.case("the debt collector", function()
  start(5000, 0) T.slide("Sales tax", 0) T.toggle("A debt collector comes in person", true) T.toggle("Tell me about it", false)
  T.fakeVh("nearby_people", function() return {} end)
  local function visit() return more().visit() end
  local function comes(sum) wipe() T.emit("bill", {from = "Clinic", what = "a cast", amount = sum}) T.wait(60) my().bills[1].age = 4 my().dunned = -99 calm_world() T.set("nextLook", 0, "=more") T.mark() tick() end
  T.later(function() T.set("visit", nil, "=more") end)      -- broken off: nobody goes on into the next case
  local came = false                             -- the first one is watched on the whole way of 22 m; the others are put beside you
  local function talks()
    local near = false
    T.till(came and 9000 or 50000, function()
      T.set("nextLook", 0, "=more") tick()
      local v = visit()
      if came and not near and v and v.state == "walks" and not T.rehearsal then
        near = true
        local at = vh.native("ENTITY::GET_ENTITY_COORDS", vh.native("PLAYER::PLAYER_PED_ID"), true)
        vh.native("ENTITY::SET_ENTITY_COORDS", v.ped, {x = at.x + 2.5, y = at.y, z = at.z}, false, false, false, false, -1.0)
      end
      return T.panel()
    end)
    came = true
    return T.panel() ~= nil
  end
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 900}) T.wait(60) my().bills[1].age = 3 calm_world() T.set("nextLook", 0, "=more") tick() T.ok("three days old: nobody comes", visit() == nil, "")
  comes(900) T.wait(60) local n, ask = T.sent("service_ask") T.ok("four days: City services are asked first", n == 1 and ask.kind == "collector" and T.sent("uninvited") == 1, n .. " asked")
  T.ok("nobody answers, so somebody comes or calls", talks(), T.notices()) T.shot("the collector") T.answer("pay") T.wait(60)
  T.ok("paid in cash, gone", owe() == 0 and T.purse() == 4100 and visit() == nil, "$" .. T.purse())
  T.set("nextLook", 0, "=more") tick() T.ok("not twice a day", visit() == nil, "")
  T.set("ours", 0) comes(900) talks() T.answer("rates") T.wait(60) T.ok("a third now, the rest is young again", owe() == 600 and my().bills[1].age == 0 and T.purse() == 3800, "$" .. owe() .. " open")
  T.set("ours", 0) comes(900) talks() T.ok("instalments once a week: that answer is grey", T.panel().options[2].why == "Once a week at most", tostring(T.panel().options[2].why)) T.answer("go") T.wait(60)
  my().put.savings, my().put.fund = 500, 600 my().walked = 0 T.set("ours", 0) comes(900) talks() T.answer("pledge") T.wait(60)
  T.ok("out of the savings, then the fund", owe() == 0 and my().put.savings == 0 and my().put.fund == 200, "$" .. my().put.savings .. " and $" .. my().put.fund)
  -- L3-2: a bill that came while he asked made the savings too small: they were taken all the same, and no bill was paid with them
  my().put.savings, my().put.fund, my().walked = 900, 0, 0 T.set("ours", 0) comes(900) talks() T.emit("bill", {from = "Tow truck", what = "your car", amount = 100}) T.wait(60) T.mark() T.answer("pledge") T.wait(60)
  T.ok("a bill came while he asked: what he takes of the savings pays the bills", my().put.savings == 0 and owe() == 100 and visit() == nil, "savings $" .. my().put.savings .. ", $" .. owe() .. " open")
  local arrive = slow() T.purse(3800, 5000) tick() T.set("ours", 0) comes(900) talks() T.answer("account") T.wait(60)
  T.ok("out of the account: open until the bank has booked it", owe() == 900 and visit() == nil, "$" .. owe())
  arrive() tick(3) T.ok("then it is settled, once", owe() == 0 and bank() == 4100 and T.purse() == 3800 and my().held == 0, "$" .. owe() .. ", account $" .. bank())
  T.purse(3800, 100) tick() comes(900) talks() T.ok("too little in the account: that answer is grey", T.panel().options[4].why == "Not enough in the account", tostring(T.panel().options[4].why)) T.answer("go") T.wait(60) wipe()
  my().score, my().walked = 600, 0 comes(900) talks() T.answer("go") T.wait(60) T.ok("walked away: ten points off, no more", my().score == 590 and owe() == 900 and visit() == nil, my().score .. ", $" .. owe())
  comes(900) talks() T.answer("go") T.wait(60) T.ok("a second time: his trip is on you", owe() == 950, "$" .. owe())
  wipe() my().walked = 0 comes(900) talks() local ped = visit() and visit().ped
  if ped then
    w.car, w.ms = true, 1 T.set("nextLook", 0, "=more") tick() T.ok("in a car that stands he goes on talking", visit() ~= nil and T.panel() ~= nil, "")
    w.ms = 12 T.set("nextLook", 0, "=more") tick() T.ok("you drive off: the talk is over, he does not come along", visit() == nil and T.panel() == nil and my().walked == 1, tostring(my().walked))
    w.car, w.ms = nil, 0
  end
  wipe() T.toggle("A debt collector comes in person", false) comes(900) T.ok("switched off: nobody comes", visit() == nil, "") wipe()
end)

T.case("the driving test with rules", function()
  start(1000, 5000) T.toggle("Driving test with rules", true) T.toggle("Licence and papers are required", true)
  local limit, red = 13.4, 100000
  T.fake("_UNNAMED::_0x0E2EAF351DD42328", function() return limit end) T.fake("PLAYER::_0x1AD78A0216DC5A93", function() return red end)
  T.fake("PLAYER::_0x67F00F0822E9711A", 100000) local against = 100000 T.fake("PLAYER::_0x7BEA0023BBB4007C", function() return against end) T.fake("PLAYER::GET_PLAYER_INDEX", 0)
  local at = {x = 0.0, y = 0.0, z = 5.0} local spot = {x = 60.0, y = 0.0, z = 5.0}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return at end) T.fake("ENTITY::GET_ENTITY_HEADING", 0.0) T.fakeVh("road_near", function() return spot, 0.0 end)
  local function begin() T.set("test", nil) my().licence = false w.car, w.ms, red = true, 12, 100000 at = {x = 0.0, y = 0.0, z = 5.0} T.press("Take the driving test") end
  local function test() return T.need("test") end
  begin() tick(5) T.ok("within the limit: no mistake", (test().wrong or 0) == 0, tostring(test().wrong))
  w.ms = 18 tick(3) T.ok("three seconds too fast: one mistake", test().wrong == 1 and T.told("too fast for this road"), T.notices()) tick(3) T.ok("counted once", test().wrong == 1, tostring(test().wrong))
  w.ms = 12 red = 200 tick(2) T.ok("a red light: the second", test().wrong == 2 and T.told("a red light"), T.notices()) red = 100000 tick() red = 200 tick()
  T.ok("the third is one too many", test() == nil and not my().licence and T.told("three mistakes"), T.notices())
  T.fakeVh("road_near", function() return {x = at.x, y = at.y, z = at.z}, 0.0 end) begin() tick(2) against = 100 T.wait(5200)
  T.ok("the game counts 'against the traffic', and you drive with the lane: no mistake", (test().wrong or 0) == 0, tostring(test().wrong))
  T.fakeVh("road_near", function() return {x = at.x, y = at.y, z = at.z}, 180.0 end) T.wait(5200) T.ok("the lane says so, too: a mistake", test().wrong == 1 and T.told("against the traffic"), T.notices())
  against = 100000 T.fakeVh("road_near", function() return spot, 0.0 end)
  begin() test().way, test().till = 900, vh.ticks() - 1 T.mark() tick() T.wait(60)
  T.ok("well driven: a place to park, and the way there", test() ~= nil and test().spot ~= nil and T.sent("guide_to") == 1, T.notices())
  at = {x = 63.5, y = 0.0, z = 5.0} tick() T.ok("rolling over it is not parking", test() ~= nil, "") T.shot("parking") w.ms = 5 tick() w.ms = 0 tick() T.ok("stopped along the road: passed", my().licence and test() == nil, T.notices())
  begin() test().way, test().till = 900, vh.ticks() - 1 tick() test().till = vh.ticks() - 1 tick() T.ok("not parked in time: failed", not my().licence and T.told("did not park"), T.notices())
  T.fakeVh("road_near", function() return nil end) begin() test().way, test().till = 900, vh.ticks() - 1 tick() T.ok("no road known here: passed without it", my().licence, T.notices())
end)

T.case("news and shares, police and loans, fines that are paid", function()
  start(3000, 5000) local market = T.need("market") local rail, port = market.rail.price, market.port.price
  T.emit("headlines", {list = {{text = "The harbour road is closed " .. vh.ticks(), kind = "traffic"}}}) T.wait(60)
  T.near("a jam: the trains gain", market.rail.price / rail, 1.018, .0005) T.near("the harbour loses", market.port.price / port, .99, .0005)
  local _, words = T.phone("invest", "stock:rail") T.ok("its page says why", words:find("In the news: The harbour road", 1, true) ~= nil, words)
  local kept = mods().store.get("news_read", nil) T.ok("it is remembered: a load does not move the shares again", type(kept) == "table" and tostring(kept[#kept]):find("harbour road", 1, true) ~= nil, "")
  T.toggle("Shares follow the news", false) rail = market.rail.price T.emit("headlines", {list = {{text = "Another one " .. vh.ticks(), kind = "traffic"}}}) T.wait(60) T.ok("switched off: nothing moves", market.rail.price == rail, "")
  T.emit("record", {open = 1, warrant = true}) T.wait(60) grey("wanted by the police: no loan", "bank", "loan", "Take the loan", "Not while the police are looking for you")
  T.emit("record", {open = 0, warrant = false}) T.wait(60)
  T.mark() T.emit("bill", {from = "Police", what = "speeding", amount = 150, kind = "fine", offence = "police-supremacy:7"}) T.wait(60) T.press("Pay what I can now") T.wait(60)
  local n, r = T.sent("record_set") T.ok("a fine that is paid is told to the record", n == 1 and r.id == "police-supremacy:7" and r.state == "paid", n .. " times")
end)

T.case("when the driving school keeps the licences", function()
  start(1000, 5000) T.toggle("Licence and papers are required", true) w.car = true
  T.ok("alone: the app has the licences", select(2, T.phone("papers", "")):find("Get your driving licence", 1, true) ~= nil, "")
  T.emit("licence", {kinds = {car = "valid", boat = "none", pilot = "none", gun = "none"}, points = 3, id_card = true, name = "Test"}) T.wait(60)
  local p = told_econ().papers T.ok("its answer counts for everybody who asks us", p.licence and p.points == 3 and not p.gun and not p.registered, tostring(p.licence) .. ", " .. p.points .. " points")
  local _, words = T.phone("papers", "") T.ok("the app gives way, the cars stay", words:find("in your wallet now", 1, true) ~= nil and words:find("Vehicle papers", 1, true) ~= nil and not words:find("Gun permit", 1, true), words)
  T.mark() T.press("Take the driving test") T.ok("and there is no second driving test", T.need("test") == nil and T.told("the driving school does the tests"), T.notices())
  T.emit("points", {points = 5}) T.wait(60) T.ok("nor a second account of points", my().points == 0, my().points .. " points")
  local function school(points) T.emit("licence", {kinds = {car = "valid", boat = "none", pilot = "none", gun = "none"}, points = points, id_card = true, name = "Test"}) T.wait(60) end
  -- the insurance goes by the school's points
  my().carInsured = true my().cars[T.need("carKey")(w.car == true and vh.native("PLAYER::PLAYER_PED_ID") or w.car)] = "Test car"
  local function week() local sum local ear = vh.on("docs", function(_, v) if v.from == "economy" then for _, d in ipairs(v.list) do if d.id == "carins" then sum = tonumber((d.sub:gsub("[^%d]", ""))) end end end end) T.emit("docs_ask", {}) T.till(3000, function() return sum ~= nil end) vh.off(ear) return sum or 0 end
  school(0) local plain = week() school(10) local dear = week() T.ok("ten points at the school: half as much again for the insurance", plain > 0 and math.abs(dear - plain * 1.5) <= 1, "$" .. plain .. ", $" .. dear)
  T.ok("the office in the browser leaves the tests to the school", (function() T.mark() T.emit("web_ask", {}) T.wait(100) local _, s = T.sent("web_site") return #s.items == 2 and s.items[2].act == "cars" end)(), "")
  -- what the school takes over
  my().licence, my().since.car, my().since.boat, my().since.gun, my().fake.gun, my().points, my().suspended = true, 4, 6, 2, true, 7, 3
  local l = told_econ().licences T.ok("licences and points for the school, a forged one is none", l ~= nil and l.car == 4 and l.boat == 6 and l.pilot == false and l.gun == false and l.points == 7 and l.suspended == 3, l and tostring(l.car) .. " " .. tostring(l.boat) .. " " .. tostring(l.gun) or "none")
  T.ok("and the points everybody hears are the school's", told_econ().points == 10, tostring(told_econ().points))
  T.mark() T.emit("forged_found", {what = "gun"}) T.wait(60) T.ok("found out: the school writes, not we", T.sent("mail") == 0 and my().since.gun == nil, T.sent("mail") .. " letters")
  T.set("schoolAt", -1e9, "=more") T.ok("it falls silent: as before", select(2, T.phone("papers", "")):find("Get your driving licence", 1, true) == nil and told_econ().points == 7, tostring(told_econ().points))
  my().since.gun, my().fake.gun = 2, true T.mark() T.emit("forged_found", {what = "gun"}) T.wait(60) T.ok("alone: our own letter", T.sent("mail") == 1, T.sent("mail") .. " letters")
end)

T.case("the gun permit, alone", function()
  start(5000, 9000) T.choose("Lifestyle", "Nothing") T.toggle("Licence and papers are required", true) T.set("recordAt", -1e9) T.set("keptAt", -1e9)
  local function card() return item("papers", "", "Gun permit") end
  local function rec(r) r.open = r.open or 0 T.emit("record", r) T.wait(60) end
  local function no(what, why) grey(what, "papers", "licence:gun", "Apply for it", why) end
  rec({open = 1}) no("not with something open in the record", "Pay your fines first")
  rec({convicted = {what = "robbery", grade = 3, days = 12, violent = true}}) no("not after a robbery", "Convicted: robbery. 12 more days")
  rec({probation = 2}) no("not on probation", "On probation: 2 more days")
  rec({who = "lucia", probation = 2}) T.ok("somebody else's probation", item("papers", "licence:gun", "Apply for it").why == nil, "")
  rec({convicted = {what = "speeding", grade = 1, days = 3}}) tap("papers", "licence:gun", "Apply for it") T.ok("a small matter does not stop it", my().gunDays == 1 and owe() == 97, "$" .. owe())
  rec({convicted = {what = "robbery", grade = 3, days = 12}}) day() T.ok("found guilty meanwhile: the check waits", my().gunDays == 1 and not my().since.gun, tostring(my().gunDays)) rec({}) day() T.ok("and goes on", my().since.gun ~= nil and card().right == "valid", card().right)
  T.mark() T.emit("licence_set", {suspend = 5, kind = "gun", why = "robbery"}) T.wait(60)
  T.ok("a letter with reason and end", T.sent("mail") == 1 and select(2, T.sent("mail")).text:find("Robbery. It does not count for 5 days", 1, true) ~= nil, select(2, T.sent("mail")).text)
  T.ok("withdrawn: the card has the days and the reason", card().right == "suspended, 5 days" and card().fields[5][2] == "Robbery" and told_econ().papers.gun == false, card().right)
  T.emit("licence_set", {suspend = 5, kind = "car"}) T.emit("licence_set", {points = 3}) T.emit("licence_set", "rubbish") T.wait(60) T.ok("the driving licence is not meant", my().suspended == 0 and my().points == 0)
  T.emit("forged", {what = "gun"}) T.wait(60) T.ok("a forged one beside it: the officer sees one, the office knows better", told_econ().papers.gun == true and told_econ().papers.forged_gun == true and my().gunHold == 5)
  T.emit("forged_found", {what = "gun"}) T.wait(60) T.ok("found out: the real one is still there, still withdrawn", my().since.gun ~= nil and told_econ().papers.gun == false and card().right == "suspended, 5 days", card().right)
  my().gunNote = "Robbery" T.need("save")() load(mods().store.get(mine())) T.ok("kept over a load", my().gunHold == 5 and card().fields[5][2] == "Robbery", tostring(my().gunHold))
  T.mark() day(4) T.ok("the last day", card().right == "suspended, 1 day", card().right) day() T.ok("valid again, without a new application", card().right == "valid" and T.told("gun permit counts again") and told_econ().papers.gun == true, T.notices())
  -- the wallet keeps it now
  T.emit("licence", {kinds = {car = "valid", boat = "none", pilot = "none", gun = "suspended"}, points = 0, permit = {who = "you", have = true, hold = 7, why = "Assault", ver = {licence = 1, economy = 99}}}) T.wait(60)
  local _, words = T.phone("papers", "") T.ok("shown here, kept there", words:find("Gun permit; ", 1, true) ~= nil and words:find("suspended, 7 days", 1, true) ~= nil and words:find("Open the wallet", 1, true) ~= nil, words)
  day() T.ok("its days are not ours to count", my().gunHold == 7, tostring(my().gunHold)) T.emit("licence_set", {suspend = 20, kind = "gun"}) T.wait(60) T.ok("nor what the court says", my().gunHold == 7, tostring(my().gunHold))
  T.set("keptAt", -1e9) T.set("schoolAt", -1e9, "=more") day() T.ok("it falls silent: we go on from there", my().gunHold == 6 and card().right == "suspended, 6 days", card().right)
end)

T.case("an older save: what you put away", function()          -- how a load is told and asked about: parts/car-trade/test.lua
  start(20000, 100000) fresh() see() local R, A = T.need("receipts"), T.need("ARRIVED")
  local function empty() for i = #R.list, 1, -1 do R.list[i] = nil end end T.later(empty) empty()
  local function undo(from) for i, e in ipairs(R.list) do if i >= (from or 1) then e.open, e.unpaid = true, true end end T.emit("purchases_answer", {how = "undo"}) T.wait(100) end
  T.choose("Where", "Index fund") T.press("Pay in from my wallet") local id for k, v in pairs(my().put) do if v > 0 then id = k end end local much = id and my().put[id] or 0
  T.ok("a fund, written down", much > 0 and #R.list == 1 and R.list[1].sum == much, "$" .. much) undo() T.ok("undone: nothing in it", my().put[id] == 0 and #R.list == 0, "$" .. my().put[id])
  A.term({days = 3, rate = .01, name = "3 days"}, 500) A.share({id = "x", name = "Share", price = 50}, 1000) A.share({id = "x", name = "Share", price = 50}, 500) my().stock.x.count = 20 my().stock.x.paid = 1000 A.shareOut({id = "x", name = "Share", count = 10, paid = 500}, 600, 600)
  T.ok("a deposit, shares, some sold", #R.list == 4 and my().stock.x.count == 20, #R.list .. " entries") undo(4) T.near("the sale undone", my().stock.x.count, 30, .001) undo(3) T.near("the second purchase", my().stock.x.count, 20, .001)
  undo() T.ok("and the rest: no shares, no deposit", my().stock.x == nil and #my().terms == 0 and #R.list == 0, #my().terms .. " deposits")
end)

T.case("how income is taxed: bands, employed, self-employed", function()
  start(5000, 0) T.choose("Lifestyle", "Nothing") T.slide("Income tax", 10)
  local X = more().X
  T.ok("one rate as before", X.tax(20000) == 2000 and X.rate(20000) == 10, "$" .. X.tax(20000))
  T.toggle("Income tax in bands", true)
  T.ok("8 % of $5,000", X.tax(5000) == 400, "$" .. X.tax(5000))
  T.ok("$20,000: 400 + 840 + 1,440", X.tax(20000) == 2680 and X.rate(20000) == 13, "$" .. X.tax(20000) .. ", " .. X.rate(20000) .. " %")
  T.ok("$30,000: 24 % of what is above 25,000", X.tax(30000) == 400 + 840 + 2340 + 1200, "$" .. X.tax(30000))
  my().inToday = 5000 day() T.ok("the bill says the rate", from("Leonida tax office") == 400 and my().bills[1].what == "8 % of $5000", my().bills[1] and my().bills[1].what) wipe()
  T.choose("How your income is taxed", "Employed") T.purse(5000, 0) see()
  T.emit("income", {from = "taxi", what = "a fare", sum = 1000, kind = "wage"}) T.wait(60) T.purse(6000, 0) see() vh.wait(4200) tick(2)
  T.ok("employed: $80 come off the wage at once", T.purse() == 5920 and my().off.taken == 80, "$" .. T.purse())
  T.emit("income", {from = "home", what = "rent", sum = 1000, kind = "rent"}) T.wait(60) T.purse(6920, 0) see() day()
  T.ok("the next day: only what the wages did not cover", from("Leonida tax office") == 80 and my().week.tax >= 160, "$" .. from("Leonida tax office")) wipe()
  T.choose("How your income is taxed", "Self-employed") my().week.tax = 0
  for _ = 1, 6 do my().inToday = 1000 day() end
  T.ok("self-employed: six days without a tax bill", from("Leonida tax office") == 0 and my().later.sum == 480 and my().later.days == 6, "$" .. my().later.sum)
  local _, words = T.phone("taxes", "") T.ok("the app says what to put aside", words:find("Put this much aside", 1, true) ~= nil, words)
  my().inToday = 1000 day() T.ok("the seventh: all of it", from("Leonida tax office") == 560 and my().later.sum == 0, "$" .. from("Leonida tax office")) wipe()
  my().inToday = 1000 day() T.choose("How your income is taxed", "Once a day") my().inToday = 1000 day() T.ok("back to employed: the rest is settled at once", from("Leonida tax office") == 160 and my().later.sum == 0, "$" .. from("Leonida tax office"))
  T.choose("How your income is taxed", "Employed") my().off = {base = 100, taken = 8, wait = 2} my().later = {sum = 50, income = 600, days = 3} T.need("save")() crash()
  T.ok("a load keeps what was held back and put aside", my().off.taken == 8 and my().off.wait == 2 and my().later.sum == 50 and my().later.days == 3, "")
end)

T.case("an audit is a talk", function()
  start(1000, 20000) T.choose("Lifestyle", "Nothing") T.slide("Income tax", 10) T.toggle("The tax office asks questions", true) calm_world()
  local X = more().X
  local function open(cheat, o) o = o or {} wipe() my().audit = nil X.audit(400, cheat, o.km or 100000, 500) if o.odd then my().audit.odd = o.odd end T.mark() day() T.wait(60) wipe() end
  local function talk() T.till(4000, function() return T.panel() end) return T.panel() end
  local function answers(...) for _, a in ipairs({...}) do if not talk() then return false end T.answer(a) T.wait(500) end return true end
  my().slips = {{day = my().days + 1, from = "taxi", what = "a fare", sum = 900, count = 3, rate = 10}}
  open(true) T.ok("a letter and a date, no bill yet", letter("three questions") and T.sent("date_add") >= 1 and from("Leonida tax office") == 0 and my().audit.day == my().days, select(2, letter("")))
  local n, c = T.sent("office_case") T.ok("and somebody waits at the counter", n > 0 and c.office == "tax", tostring(n))
  tap("taxes", "audit", "Call the tax office now") T.ok("the first question is about wages", talk() ~= nil and T.told("payslip"), T.notices()) T.shot("the audit")
  T.ok("a payslip is there: no need for a story", (T.panel().options[1].why or "") == "" and T.panel().options[3].why ~= nil, tostring(T.panel().options[1].why) .. ", " .. tostring(T.panel().options[3].why)) T.answer("show") T.wait(500)
  T.ok("the drives that never were: no logbook says so", talk() ~= nil and T.panel().options[1].why == "It does not say what you wrote", tostring(T.panel() and T.panel().options[1].why)) T.answer("none") T.wait(500)
  talk() T.answer("show") T.wait(500)
  T.ok("one receipt missing: the refund comes back", from("Leonida tax office") == 400 and my().audit == nil and T.sent("offence") == 0, "$" .. from("Leonida tax office"))
  open(true) luck(.9) X.talk("Tax office") answers("show", "story", "show") T.ok("a story that is seen through: dearer, and in the record", from("Leonida tax office") > 400 and T.sent("offence") == 1, "$" .. from("Leonida tax office"))
  open(true) luck(.1) X.talk("Tax office") answers("show", "story", "show") T.ok("a story that is believed: nothing to pay", from("Leonida tax office") == 0 and T.sent("offence") == 0, "$" .. from("Leonida tax office"))
  open(false) T.emit("logbook", {from = "dashboard", days = 7, all = 100000, work = 90000, hand = 1000, drives = 9}) X.talk("Tax office") T.wait(100) local was = my().score answers("show", "show", "show")
  T.ok("honest, with a logbook: all in order, and the score rises", from("Leonida tax office") == 0 and my().score > was, my().score .. "")
  open(false, {odd = 5000}) X.talk("Tax office") answers("show", "none") T.ok("money nobody can explain is the third question", talk() ~= nil and T.told("nobody knows from where"), T.notices()) T.answer(nil) T.wait(300)
  T.ok("broken off: it is asked another time", my().audit ~= nil, "") day(2) T.ok("no answer within two days: they decide alone", my().audit == nil and from("Leonida tax office") > 0, "$" .. from("Leonida tax office"))
  open(true) T.need("save")() crash() T.ok("a load keeps the audit", my().audit ~= nil and my().audit.sum == 400 and my().audit.day ~= nil, "")
  T.toggle("The tax office asks questions", false) wipe() day() T.ok("switched off: a letter and the bill, as before", my().audit == nil and from("Leonida tax office") == 600, "$" .. from("Leonida tax office"))
end)

T.case("the score and its reasons", function()
  start(5000, 0) T.choose("Lifestyle", "Nothing") wipe()
  day() T.ok("a day without a late bill", my().marks[1].by == 3 and my().score == 603, tostring(my().score))
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 100}) T.wait(60) day(2) local seen for _, m in ipairs(my().marks) do seen = seen or m.why == "Clinic, a late bill" and m.by == -15 end
  T.ok("a late bill has a name", seen, my().marks[1].why) local _, words = T.phone("bank", "score") T.ok("the page says why", words:find("Clinic, a late bill", 1, true) ~= nil, words)
  my().score = 850 my().marks = {} T.need("rate")(5, "too much") T.ok("at the top nothing is written down", #my().marks == 0, "")
  for i = 1, 12 do T.need("rate")(-1, "reason " .. i) end T.ok("the last eight, no more", #my().marks == 8 and my().marks[1].why == "reason 12", #my().marks .. "") T.need("save")() crash() T.ok("and after a load", #my().marks == 8, "")
end)

T.case("a loan for something certain", function()
  start(1000, 20000) T.choose("Lifestyle", "Nothing") my().score = 700 my().proof = {9000}
  grey("the large one wants a better score", "bank", "purpose:car", "Borrow $50,000", "For that much the score has to be 740")
  my().proof = {} T.emit("business_state", {list = {{id = 1, name = "Corner shop", worth = 60000, registered = true}, {id = 2, name = "Bait shop", worth = 9000, registered = false}}}) T.wait(60)
  grey("a shop without papers", "bank", "purpose:business", "Borrow $40,000", "Register Bait shop first, at the town hall")
  T.emit("business_state", {list = {{id = 1, name = "Corner shop", worth = 60000, registered = true}}}) T.emit("business_state", 7) T.wait(60) T.ok("registered shops stand for the loan, without wages", T.need("C", "=credit").whyLoan("business", 40000) == nil and select(2, T.phone("bank", "purpose:business")):find("$60,000", 1, true) ~= nil, tostring((T.need("C", "=credit").whyLoan("business", 40000))))
  T.emit("business_state", {list = {}}) T.wait(60) T.ok("without a shop only wages count", T.need("C", "=credit").whyLoan("business", 40000) ~= nil)
  my().proof = {} grey("and wages", "bank", "purpose:car", "Borrow $25,000", "Earn $2,500 in seven days first, $0 so far") my().proof = {9000}
  tap("bank", "purpose:car", "Borrow $25,000") see() T.ok("into the account, no income", bank() == 45000 and my().loan.left == 25000 and my().loan.kind == "car" and my().inToday == 0, "$" .. bank())
  grey("one at a time", "bank", "purpose:business", "Borrow $15,000", "You still have a loan")
  local rate = my().loan.rate T.emit("car_bought", {from = "market", model = "nosuchcar", name = "Test car", sum = 24000}) T.wait(60) T.ok("a car bought: the bank is content", my().loan.proof == true, "")
  T.need("save")() crash() T.ok("a load keeps what it was for", my().loan.kind == "car" and my().loan.proof == true, "") day(4) T.ok("the interest stays", my().loan.rate == rate, tostring(my().loan.rate)) wipe()
  my().loan = {left = 10000, rate = .02, days = 20, amount = 10000, kind = "business", age = 0} day(2) T.ok("two days: still time", my().loan.rate == .02, "") T.mark() day() T.ok("the third day: twice the interest", my().loan.rate == .04 and letter("what was the loan for"), tostring(my().loan.rate)) wipe()
  T.emit("expense", {from = "business", what = "a new shop: Kiosk", sum = 9000, kind = "invest"}) T.wait(60) T.ok("late, but shown", my().loan.proof == true, "")
  local left = my().loan.left T.purse(0, 50000) see() tap("bank", "loan", "Pay it back from the account") see() T.ok("paid back out of the account", my().loan == nil and bank() == 50000 - left, "$" .. bank())
end)

T.case("instalments", function()
  start(5000, 0) T.choose("Lifestyle", "Nothing") calm_world() local C = more().C
  T.emit("bill", {from = "Police", what = "speeding", amount = 1000, kind = "fine", offence = "x:1"}) T.wait(60) T.mark()
  tap("bank", "debts", "Ask for instalments") T.till(2000, function() return T.panel() end) T.shot("instalments")
  T.ok("three ways, the sum with it", T.panel() and T.panel().options[2].right == "$210 a day", T.panel() and T.panel().options[2].right) T.answer("5") T.wait(60)
  T.ok("the bills are gone, five parts are to come", owe() == 0 and my().rates.left == 1050 and my().rates.days == 5, "$" .. (my().rates and my().rates.left or 0))
  T.ok("not a second agreement", C.whyParts() == "Instalments run already", tostring(C.whyParts()))
  day() T.ok("the first part", from("Instalments") == 210 and my().bills[1].what == "part 1 of 5", my().bills[1] and my().bills[1].what) wipe() T.need("save")() crash() T.ok("a load keeps them", my().rates.left == 840 and my().rates.offences[1] == "x:1", "")
  T.mark() for _ = 1, 4 do day() if my().rates then wipe() end end local n, o = T.sent("record_set")
  T.ok("the last part: done, and the fine is off the record", my().rates == nil and my().bills[1].what == "part 5 of 5" and n == 1 and o.state == "paid", my().bills[1] and my().bills[1].what) wipe()
  my().agreed = -99 T.emit("bill", {from = "Clinic", what = "a cast", amount = 1000}) T.wait(60) C.parts(10) day() day(3) T.ok("a part open for three days: the rest at once", my().rates == nil and owe() >= 1100 - 1 and my().score < 600, "$" .. owe())
end)

T.case("a fine that is taken back", function()
  start(5000, 0) T.choose("Lifestyle", "Nothing") calm_world()
  T.emit("bill", {from = "Court", what = "a fine", amount = 400, kind = "fine", offence = "x:2"}) T.emit("bill", {from = "Clinic", what = "a visit", amount = 50}) T.wait(60)
  local purse = vh.cash() T.need("payOff")(100) T.emit("bill_drop", {from = "court", offence = "x:2", amount = 400}) T.wait(60)
  T.ok("a fine taken back: its bill falls away, the $100 paid on it come back, the other bill stays", owe() == 50 and vh.cash() == purse + 100, "$" .. owe() .. " open, $" .. vh.cash() - purse) wipe()
  my().rates = {left = 500, days = 5, of = 5, offences = {"x:3"}} T.emit("bill_drop", {from = "court", offence = "x:3", amount = 500}) T.wait(60) T.ok("one in instalments ends them", my().rates == nil)
  do local give, was = T.need("giveBack", "=credit"), vh.cash() + vh.bank() see() my().inToday = 0 give(6000) tick(8) T.ok("$6,000 come back", vh.cash() + vh.bank() == was + 6000, vh.cash() + vh.bank() - was)
    T.fakeVh("cash_add", function() return false, "the wallet is full" end) local bank = vh.bank() give(300) tick(8) T.ok("a full wallet: into the account", vh.bank() == bank + 300, vh.bank() - bank) T.fakeVh("cash_add", nil)
    -- L3-3: through the account it was counted as money earned: taxed, and the bank asked where it came from
    see() T.ok("what comes back through the account is no income", my().inToday == 0 and my().held == 0 and T.need("ours") == 0, "in today $" .. my().inToday) end
  -- L3-64: a fine paid in part and then turned into instalments: what was paid before was forgotten, and the whole fine came off the rest
  do T.emit("bill", {from = "Court", what = "a fine", amount = 400, kind = "fine", offence = "x:4"}) T.emit("bill", {from = "Clinic", what = "a visit", amount = 300}) T.wait(60)
    for _, x in ipairs(my().bills) do if x.offence == "x:4" then x.left, x.paid = 300, 100 end end      -- $100 were paid on it before
    local cash = vh.cash()
    local credit, C = T.need("C", "=credit"), my()
    T.ok("instalments agreed for both, and the fine keeps what was paid on it", credit.parts(5) == true and C.rates ~= nil and C.rates.fines["x:4"].left == 300 and C.rates.fines["x:4"].paid == 100, tostring(credit.whyParts()))
    local left = C.rates.left
    T.emit("bill_drop", {from = "court", offence = "x:4", amount = 400}) T.wait(60)
    T.ok("taken back: what was open of it comes off, not the whole fine", my().rates ~= nil and my().rates.left == left - 300, tostring(my().rates and my().rates.left) .. " of " .. left)
    T.ok("and the $100 paid before come back", vh.cash() == cash + 100, vh.cash() - cash)
    T.emit("bill_drop", {from = "court", offence = "x:4", amount = 400}) T.wait(60) T.ok("told twice: once", vh.cash() == cash + 100 and my().rates.left == left - 300)
    my().rates = {left = 500, days = 5, of = 5, offences = {"x:9"}, fines = {}} my().bills = {{id = 900, from = "Instalments", what = "part 1 of 5", left = 100, age = 3}} T.need("partsDay", "=credit")() T.wait(60)
    local rest = my().bills[#my().bills] T.ok("a plan broken off: the whole rest, and it knows its fine", my().rates == nil and rest and rest.left == 600 and rest.offences and rest.offences[1] == "x:9", vh.json.encode(rest))
    local full = {{id = 900, from = "Instalments", what = "part 1 of 5", left = 100, age = 3}}      -- a full list: the rest goes into the newest that is no fine
    for k = 1, 20 do full[#full + 1] = {id = 900 + k, from = "Shop", what = "goods", left = 10, age = 0} end
    full[#full + 1] = {id = 950, from = "Police", what = "a fine", left = 10, age = 0, offence = "x:7"}
    my().rates = {left = 500, days = 5, of = 5, offences = {"x:9"}, fines = {}} my().bills = full T.need("partsDay", "=credit")() T.wait(60)
    local fine, into = my().bills[#my().bills], my().bills[#my().bills - 1]
    T.ok("a full list: the bill with the rest in it knows the fine, not the one behind it", fine.offence == "x:7" and fine.offences == nil and into.left == 610 and into.offences and into.offences[1] == "x:9", vh.json.encode({fine, into}))
    T.mark() T.need("settled")(rest) T.wait(60) local k, r = T.sent("record_set") T.ok("paid at last, the fine is off the record", k == 1 and r.id == "x:9" and r.state == "paid", k)
    my().rates = nil wipe() end
end)

T.case("a debt that is never paid, step by step", function()
  start(5000, 0) T.choose("Lifestyle", "Nothing") T.toggle("Debts are collected in steps", true) calm_world() my().put.savings = 300
  T.emit("bill", {from = "Clinic", what = "an operation", amount = 9000}) T.wait(60)
  day(4) T.ok("four days: nothing yet", my().force == 0, my().force .. "") T.mark() day() T.ok("five: a letter", my().force == 1 and letter("a last word"), select(2, letter("")))
  day(2) T.ok("seven: the wages", my().force == 2, my().force .. "")
  local was = owe() T.emit("income", {from = "taxi", what = "a fare", sum = 900, kind = "wage"}) T.wait(60) T.purse(5900, 0) see() vh.wait(4200) tick(2) T.ok("a third of the wage goes to the bill", owe() == was - 300 and T.purse() == 5600, "$" .. owe())
  day(3) T.ok("ten: the savings", my().force == 3 and my().put.savings < 1, "$" .. my().put.savings) T.mark() day(3) local n, ask = T.sent("seize_ask") T.ok("thirteen: a car is asked for", n == 1 and ask.sum == owe(), n .. "")
  T.emit("seized", {id = "somebody", name = "Bison", sum = 99999}) T.wait(60) T.ok("an answer to somebody else is none", owe() > 0, "") T.emit("seized", {id = ask.id, name = "Bison", sum = ask.sum + 700}) T.wait(60)
  T.ok("sold: the debt is paid, the rest is yours", owe() == 0 and my().held == 700, "$" .. my().held) T.mark() day() T.ok("and the office closes the matter", my().force == 0, my().force .. "")
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 900}) T.wait(60) my().bills[1].age = 6 T.fakeVh("mission", function() return true end) day() T.ok("nothing is taken in a mission", my().force == 0, "")
  T.fakeVh("mission", function() return false end) day() T.ok("after it the letter comes first", my().force == 1, my().force .. "") T.toggle("Debts are collected in steps", false) day(9) T.ok("switched off: no further", my().force == 1, my().force .. "") wipe()
end)

T.case("a plan with a trustee", function()
  start(5000, 0) T.choose("Lifestyle", "Nothing") local C = more().C
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 1000}) T.wait(60) T.ok("small debts have no plan", C.whyPlan() == "Only from $2,000 of debt", tostring(C.whyPlan()))
  T.emit("bill", {from = "Clinic", what = "an operation", amount = 9000}) T.wait(60) my().put.savings = 500 tap("bank", "debts", "A plan with a trustee")
  T.ok("the bills are in it, the cash stays yours", owe() == 0 and T.purse() == 5000 and my().plan.debt == 10000 and my().plan.paid == 500 and my().put.savings == 0, "$" .. T.purse())
  T.mark() T.need("say")() T.wait(60) local _, e = T.sent("economy") T.ok("the others hear of it", e.plan == 10 and type(e.insured) == "table" and e.employed == true, tostring(e.plan))
  my().inToday = 1500 day() T.ok("two fifths of what is above the free sum", from("Trustee") == math.floor((1500 - T.need("S", "=more").cost(500)) * .4), "$" .. from("Trustee")) wipe() T.need("save")() crash() T.ok("a load keeps the plan", my().plan and my().plan.left == 9, "")
  day(9) T.ok("ten days: free, and the banks talk to you", my().plan == nil and my().broke == 0 and my().score >= 480 and from("Trustee") == 0, my().score .. "")
  T.emit("bill", {from = "Clinic", what = "an operation", amount = 9000}) T.wait(60) C.plan() my().inToday = 5000 day() day(4) T.ok("your part never paid: the old debt is back", my().plan == nil and owe() > 5000 and my().score < 480, "$" .. owe())
end)

T.case("four more insurances", function()
  start(5000, 0) T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) my().days = 1
  for _, name in ipairs({"Liability insurance", "Legal insurance", "Loss of work", "Business insurance"}) do tap("bank", "insurance", name) end
  T.emit("bill", {from = "Another driver", what = "damage to a car", amount = 4000, kind = "damage"}) T.wait(60) T.ok("damage to others: $250 are yours", owe() == 250, "$" .. owe()) wipe()
  T.emit("bill", {from = "Lawyer", what = "your matter", amount = 1000}) T.wait(60) T.ok("a lawyer: a fifth is yours", owe() == 200, "$" .. owe()) wipe()
  T.emit("expense", {from = "business", what = "a new window, Kiosk", sum = 1000, kind = "invest", free = true, till = true, damage = true}) T.wait(60) T.ok("a broken window: seven tenths come back", my().held == 700, "$" .. my().held) my().held = 0
  my().slips = {{day = 1, from = "taxi", what = "a fare", sum = 1000, count = 3, rate = 10}} T.emit("bill", {from = "Clinic", what = "a cast", amount = 100, kind = "medical"}) T.wait(60) wipe() day() T.ok("hurt, no wages: three fifths of a usual day", my().held == 600, "$" .. my().held)
  day(4) T.ok("three days, no more, and the premiums came", my().held == 1800 and from("Loss of work") > 0 and from("Legal insurance") > 0, "$" .. my().held) wipe() my().held = 0
  T.mark() T.emit("docs_ask", {}) T.wait(60) T.emit("doc_do", {from = "economy.cover", id = "ins:legal", act = "end"}) T.wait(60) T.ok("ended in Documents", my().cover.legal == nil and my().cover.liability == true, "") T.need("save")() crash() T.ok("a load keeps them", my().cover.liability == true and my().cover.legal == nil, "")
  tap("bank", "insurance", "Liability insurance") T.emit("bill", {from = "Another driver", what = "damage to a car", amount = 4000, kind = "damage"}) T.wait(60) T.ok("cancelled: all of it is yours", owe() == 4000, "$" .. owe()) wipe()
end)

T.case("what counters of the offices do for you", function()
  start(5000, 0) T.toggle("Licence and papers are required", true) calm_world() local key = vh.find_model("bison") or vh.joaat("bison") T.fakeVh("find_model", function() return key end) local id = string.format("reg:%X", key)
  T.mark() T.emit("car_bought", {from = "market", model = "bison", name = "Bison", sum = 9000}) T.wait(60) local n, c = T.sent("office_case")
  T.ok("a car bought: a letter, and a matter at the licence office", letter("your new car") and n == 1 and c.office == "licence" and c.id == id, tostring(n)) T.emit("car_bought", {from = "market", model = "bison", name = "Bison"}) T.wait(60) T.ok("once", #my().unreg == 1, "")
  T.mark() T.emit("office_do", {from = "economy", id = id, act = "register", clerk = "Ms Ortega"}) T.wait(60) local m, said = T.sent("office_said") T.ok("registered at the counter", m == 1 and said.ok and my().cars[id:sub(5)] == "Bison" and from("Motor vehicle office") == 85 and #my().unreg == 0, T.notices()) wipe()
  T.mark() T.emit("office_do", {from = "economy", id = id, act = "register"}) T.emit("office_do", 7) T.emit("office_do", {from = "home", id = id}) T.wait(60) local k, no = T.sent("office_said") T.ok("a second time: no, and why", k == 1 and no.ok == false and no.text ~= "", tostring(k))
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 1000}) T.wait(60) T.mark() T.emit("office_ask", {}) T.wait(60) local found for _, v in ipairs(T.all and T.all("office_case") or {}) do found = found or v.id == "parts" end local _, last = T.sent("office_case") T.ok("open bills: instalments at the tax office", last.id == "parts" and last.office == "tax", tostring(last.id))
  T.emit("office_do", {from = "economy", id = "parts", act = "talk", clerk = "Mr Bell"}) T.till(3000, function() return T.panel() and T.sent("office_said") > 0 end) T.ok("the clerk hears that the talk goes on by itself", (select(2, T.sent("office_said")) or {}).more == true) T.answer("3") T.wait(60) T.ok("agreed at the counter", my().rates ~= nil and my().rates.days == 3, "") my().rates = nil
  my().week.way = 5000 T.emit("trip_fix", {day = 10 ^ 9, metres = 3000, work = false}) T.wait(60) T.ok("a drive put right in the logbook", my().week.way == 2000, my().week.way .. "") T.emit("trip_fix", {day = -1, metres = 3000, work = true}) T.wait(60) T.ok("last week's are closed", my().week.way == 2000, my().week.way .. "")
end)

T.case("a counter of the bank", function()
  start(5000, 9000) T.mark() T.emit("bank_ask", {}) T.wait(60) local n, b = T.sent("bank") T.ok("it knows the score and the limit", n == 1 and b.score == 600 and b.limit == 2500 and #b.offers == 4, tostring(n))
  local function wants(v) T.mark() T.emit("bank_do", v) T.wait(60) local _, d = T.sent("bank_done") return d end
  T.ok("more than the score allows: no", wants({id = 1, act = "borrow", sum = 5000}).ok == false and my().loan == nil, "") T.ok("a loan", wants({id = 2, act = "borrow", sum = 1000}).ok == true and my().loan.left == 1000, "") see()
  T.ok("and back", wants({id = 3, act = "repay", sum = 1000}).ok == true and my().loan == nil, "") see()
  T.ok("put aside", wants({id = 4, act = "save", sum = 500}).ok == true, "") see() T.ok("it is in the savings", my().put.savings == 500 and bank() == 8500, "$" .. bank()) T.ok("no more out than is in", wants({id = 5, act = "unsave", sum = 600}).ok == false, "")
  T.emit("bill", {from = "Clinic", what = "a cast", amount = 300}) T.wait(60) T.ok("a bill", wants({id = 6, act = "pay", sum = 300, of = my().bills[1].id}).ok == true, "") see() T.ok("paid out of the account", owe() == 0 and bank() == 8200, "$" .. bank())
  my().frozen = 2 local d = wants({id = 7, act = "save", sum = 10}) T.ok("frozen: no, and why", d.ok == false and d.why:find("frozen", 1, true) ~= nil, tostring(d.why)) my().frozen = 0 T.ok("something unknown", wants({id = 8, act = "dance", sum = 1}).ok == false, "")
end)

T.case("another character", function()
  start(5000, 50000) T.choose("Lifestyle", "Nothing") T.toggle("A freeze takes your bank balance", true)
  local key = mods().model_key(vh.native("PLAYER::PLAYER_PED_ID"))
  local function be(k, wallet, account) w.dark = true tick() T.fakeVh("model_key", function() return k end) T.purse(wallet, account) tick() w.dark = false tick(8) end
  T.later(function() mods().store.set("who_77", nil) end)
  my().score = 640 T.press("Test: a bill of $25") T.press("Test: freeze the account")
  for _ = 1, 10 do if not T.need("moving") then tick() end end
  be(0x77, 100, 200) T.ok("their own bills, score and account", owe() == 0 and my().score == 600 and my().held == 0 and bank() == 200, "holds $" .. my().held .. ", account $" .. bank())
  be(key, 5000, 1) T.ok("back again: yours, and the bank still holds your money", owe() == 25 and my().score == 640 and my().held == 49999, "holds $" .. my().held)
  T.press("End the investigation now") tick(8) T.ok("it comes back", bank() == 50000, "$" .. bank())
  T.set("nextCollect", vh.ticks() + 10 ^ 9) local page = item("bank", oldest(), "Pay from the wallet") be(0x77, 100, 200) T.emit("bill", {from = "Clinic", what = "a cast", amount = 60}) T.wait(100) T.mark() page.on()
  T.ok("the page of the other one is still open: it takes nothing", T.purse() == 100 and owe() == 60, "$" .. T.purse()) wipe() be(key, 5000, 50000)
  tap("bank", oldest(), "Pay from the account") be(0x77, 100, 200) be(key, 5000, 49975) T.ok("a transfer just before the change", owe() == 0 and bank() == 49975, "$" .. owe() .. " open")
end)

-- the account book of the menu. Another mod books here through a run of its own, as the parts of Better Life do.
local function books(id, sum, why, pot)                      -- as that mod or part would, with the real functions
  local run = {part = {id = id}}
  local fn = pot == "bank" and (sum > 0 and vh.bank_add or vh.bank_take) or sum > 0 and vh.cash_add or vh.cash_take
  local function go() return run and fn(math.abs(sum), why) end
  local ok, no = go()
  if not ok then error("not booked: " .. tostring(no), 2) end
end
local function bare() w.frames = true T.choose("Lifestyle", "Nothing") T.slide("Sales tax", 0) cfg.fees = false end
local function look() return my().look.days[1] end
local function pots() return T.need("L", "=more").pots() end
local function loaded(state) T.fakeVh("save_state", function() return state end) T.emit("save_loaded", state) T.wait(50) tick(8) end

T.case("the account book: who paid it", function()
  start(1000, 5000) bare()
  books("injuries", 300, "Money back") see()
  T.ok("booked and called nothing: the book has the name", my().src.none == 0 and my().src.back == 300 and look().inn.injuries == 300 and not look().inn.none, T.says("Where it came from"))
  T.ok("it is explained, and no tax falls due on it", my().clean == 300 and T.need("M").taxable() == 0, "$" .. T.need("M").taxable())
  T.purse(1500) see() T.ok("the game paid it: nobody has a word for it", my().src.none == 200 and look().inn.none == 200, T.says("Where it came from"))
  books("taxi", 400, "A fare") T.emit("income", {from = "taxi", what = "A fare", sum = 400, kind = "wage"}) see()
  T.ok("announced after it was booked: a wage, once", my().src.wage == 400 and my().src.back == 300 and look().inn.taxi == 400 and my().slips[1].sum == 400, T.says("Where it came from"))
  T.emit("income", {from = "taxi", what = "A fare", sum = 100, kind = "wage"}) T.wait(20) books("taxi", 100) see()
  T.ok("announced before it was booked: the same", my().src.wage == 500 and my().src.back == 300 and #T.need("moved", "=ledger") == 0, T.says("Where it came from"))
  books("backroom", 250, "For a small favour") see() T.ok("the back room stays under the table, and unexplained", my().src.dirty == 250 and pots().unexplained == T.purse() - my().clean, "$" .. my().src.dirty)
  books("market", -120, "A radio") see() T.ok("spent there: it is known where", look().out.shop == 120, "$" .. tostring(look().out.shop))
  books("needs", -30, "A burger") see() T.ok("and food is food, not shopping", look().out.food == 30 and look().out.shop == 120, "$" .. tostring(look().out.food))
  books("car-care", -200, "Oil") see() T.emit("expense", {from = "car-care", sum = 200, what = "Oil", kind = "car"}) T.wait(20)
  T.ok("named by its mod a moment later: not twice", look().out.car == 200 and look().out.shop == 120, "$" .. tostring(look().out.car))
  T.emit("expense", {from = "needs", sum = 40, what = "A pizza"}) T.wait(20) books("needs", -40) see() T.wait(20)
  T.ok("the other way round as well", look().out.food == 70 and look().out.shop == 120, "$" .. look().out.food)
  books("home", -500) books("home", 500, nil, "bank") see()
  T.ok("carried from the wallet to the account: neither earned nor spent", #T.need("moved", "=ledger") == 0 and not look().inn.home, tostring(look().inn.home))
  my().suspicion = 0 books("street-life", 20000, "Settlement", "bank") see()
  T.ok("a mod pays a large sum into the account: the bank can read where it is from", my().suspicion == 0 and my().src.back == 20300, "suspicion " .. my().suspicion)
  T.purse(T.purse(), bank() + 20000) see() T.ok("nobody booked it: the bank asks", my().suspicion > 0, "suspicion " .. my().suspicion) my().suspicion = 0
end)

T.case("the account book: an income that never came", function()
  start(1000, 5000) bare()
  T.emit("income", {from = "courier", what = "A parcel", sum = 700, kind = "wage"}) tick()
  T.ok("told: on the payslip", my().slips[1].sum == 700 and look().inn.courier == 700, "$" .. my().slips[1].sum)
  local told = T.need("told", "=more") told[1].till = 0
  T.purse(1010) see() T.ok("nothing came of it: off the payslip and out of the glance", #my().slips == 0 and not look().inn.courier, tostring(look().inn.courier))
  T.emit("income", {from = "courier", what = "A parcel", sum = 700, kind = "wage"}) T.wait(20) books("courier", 450) see()
  told[1].till = 0 T.purse(T.purse() + 10) see() T.ok("a part came: that stays", my().slips[1].sum == 450 and look().inn.courier == 450, "$" .. my().slips[1].sum)
end)

T.case("the account book: pages, search and receipts", function()
  start(1000, 5000) bare()
  local _, all = vh.ledger{max = 0}
  books("taxi", 400, "A fare") books("needs", -30, "A burger") books("needs", -300, nil, "bank") see()
  local _, words = T.phone("bank", "") T.ok("a row in the bank", item("bank", "", "Account book").open == "ledger", words)
  _, words = T.phone("bank", "ledger")
  T.ok("four pots", item("bank", "ledger", "Cash").right == "$1,370" and item("bank", "ledger", "Account").right == "$4,700" and item("bank", "ledger", "Tied up").right == "$0" and item("bank", "ledger", "Unexplained").right ~= nil, words)
  dial("bank", "ledger", "Time", "All of it") _, words = T.phone("bank", "ledger")
  T.ok("each booking with its reason, the newest first", words:find("Food and drink; ", 1, true) ~= nil and words:find("A burger; ", 1, true) ~= nil and words:find("A fare; ", 1, true) ~= nil and words:find("A burger", 1, true) < words:find("A fare", 1, true), words)
  T.ok("with the sum", item("bank", "ledger", "A fare").right == "+ $400" and item("bank", "ledger", "A burger").right == "- $30", item("bank", "ledger", "A fare").right)
  dial("bank", "ledger", "Booked by", "Downtown Cab") _, words = T.phone("bank", "ledger")
  T.ok("only one mod", words:find("A fare", 1, true) ~= nil and not words:find("A burger", 1, true), words)
  item("bank", "ledger", "Booked by").on(1) for _ = 1, 40 do if item("bank", "ledger", "Booked by").right == "everybody" then break end item("bank", "ledger", "Booked by").on(1) end
  dial("bank", "ledger", "Pot", "Account") _, words = T.phone("bank", "ledger") T.ok("only one pot", not words:find("A fare", 1, true) and words:find("- $300", 1, true) ~= nil, words)
  dial("bank", "ledger", "Pot", "All pots")
  local open = item("bank", "ledger", "A fare").open _, words = T.phone("bank", open)
  T.ok("a receipt", words:find("Receipt; A fare; Downtown Cab; + $400", 1, true) == 1 and words:find("no money moved", 1, true) == nil, words)
  _, words = T.phone("bank", "ledger:999999") T.ok("one that is not there", words:find("not in the book any more", 1, true) ~= nil, words)
  local _, now = vh.ledger{max = 0} T.ok("the sums are those of the money", now.cash - all.cash == 370 and now.bank - all.bank == -300, now.cash - all.cash .. ", " .. now.bank - all.bank)
  my().put.savings = 800 my().held = 200 vh.ledger_note("tied", 150, "Test bail") T.ok("tied up: invested, held", pots().tied == 1000 or pots().tied == 1150, "$" .. pots().tied) vh.ledger_note("tied", -150, "Test bail")
  _, words = T.phone("bank", "tied") T.ok("and where it is", words:find("Invested; Savings, funds, fixed deposits and shares; $800; Held by the bank", 1, true) ~= nil, words)
  my().put.savings, my().held = 0, 0
  T.ok("the page in the menu says the same", T.says("Tied up") == "$0" and T.says("Cash") == "$1,370", tostring(T.says("Cash")))
end)

T.case("the account book: after a load", function()
  start(1000, 5000) bare()
  loaded{matched = true, day = 1} T.mark()
  T.ok("nothing to compare with yet, or it agrees", my().gap == nil, T.says("Book and money"))
  books("taxi", 200, "A fare") see() T.purse(1150) see()     -- 50 of it spent in the game
  T.ok("what you do in the game is no question", my().gap == nil and T.purse() == 1150, T.says("Book and money"))
  loaded{matched = true, day = 1} T.ok("the save agrees with the book", my().gap == nil and T.says("Book and money") == "they agree", T.says("Book and money"))
  T.purse(850) T.mark() local was, sent = T.purse(), T.purse()
  loaded{matched = true, day = 1}
  T.ok("something is missing: it says so, and nothing is booked", my().gap ~= nil and my().gap.sum == -300 and T.purse() == was and T.told("Something is missing: $300"), T.notices())
  local _, words = T.phone("bank", "gap") T.ok("the question", words:find("Something is missing; $300", 1, true) ~= nil and words:find("Lost or stolen", 1, true) ~= nil, words)
  tap("bank", "gap", "Lost or stolen")
  local e = vh.ledger{pot = "unexplained", max = 1}[1]
  T.ok("the answer is a note, no money", my().gap == nil and e.sum == -300 and e.why == "After a load: Lost or stolen" and T.purse() == 850 and bank() == 5000, e.why)
  T.purse(850, 7000) loaded{matched = true, day = 1} T.ok("something is too much", my().gap ~= nil and my().gap.sum == 2000 and my().gap.bank == 2000, my().gap and my().gap.sum)
  T.press("What was it?") T.ok("asked in the menu too", T.panel() ~= nil and T.answer("1") ~= false and my().gap == nil, "")
  T.purse(20) loaded{older = true, day = 1} T.ok("a save the stores do not belong to: the book goes on from its money", my().gap == nil, "")
  T.purse(500) loaded{matched = true, day = 1} T.ok("and compares from there", my().gap ~= nil and my().gap.sum == 480, my().gap and my().gap.sum) my().gap = nil
  T.purse(560) loaded{matched = true, day = 1} T.ok("a few dollars are no question", my().gap == nil, "")
end)

T.case("the laundrette", function()
  start(10000, 5000) bare() my().clean = 4000
  local _, words = T.phone("bank", "wash") T.ok("what nobody can explain", item("bank", "wash", "In your wallet").right == "$6,000", words)
  dial("bank", "wash", "How much", "half of it")
  local ask = tap("bank", "wash", "Hand over $3,000") see()
  T.ok("it asks first and says what comes back", ask == "Give them $3,000? Tomorrow $2,400 are in your account.", ask)
  T.ok("handed over: no spending", T.purse() == 7000 and my().outToday == 0 and my().wash.sum == 3000 and pots().tied == 3000 and pots().unexplained == 3000, "$" .. pots().unexplained)
  local _, s = vh.ledger{from = "economy", max = 0} T.ok("noted as tied up", s.tied >= 3000, "$" .. s.tied)
  T.need("L", "=more").wash(500) T.ok("one at a time", T.purse() == 7000 and T.told("They still have the last one"), T.notices())
  local taxed = T.need("M").taxable() day() tick(6)
  T.ok("the next day a part of it is in the account", bank() == 7400 and my().wash == nil and pots().tied == 0, "$" .. bank())
  T.ok("as the income of a shop, and taxed like it", my().src.shop == 2400 and my().inToday == 2400 and T.need("M").taxable() == 2400 and my().suspicion == 0, "$" .. my().src.shop .. ", before $" .. taxed)
  T.need("L", "=more").wash(1000) see() T.need("L", "=more").risk = function() return 1 end T.mark() day() tick(6)
  T.ok("found by the police: gone, and on record", my().wash == nil and bank() == 7400 and T.sent("offence") > 0 and pots().tied == 0, "$" .. bank())
  T.need("L", "=more").risk = function() return 0 end T.later(function() T.part("economy", false) T.part("economy", true) end)
  T.need("L", "=more").wash(1000) see() T.fakeVh("bank_add", function() return false, "not now" end) day() tick(4)
  T.ok("the account can't be reached: it waits there", my().wash ~= nil and my().wash.sum == 1000 and bank() == 7400, "$" .. bank())
  crash() T.ok("and it is not forgotten", my().wash ~= nil and my().wash.back == 800, "") my().wash = nil vh.ledger_note("tied", -1000, "At the laundrette")
  my().frozen = 1 T.ok("not while the account is frozen", T.need("L", "=more").whyWash(500) == "Not while the account is frozen", "") my().frozen = 0
end)

T.case("a loan for a home, and the mortgage", function()
  start(1000, 5000) bare() my().score = 700 my().proof = {14000, 14000}      -- $4,000 a day
  grey("the mortgage of nobody: 40 % of a day must do", "bank", "purpose:home", "Borrow $30,000", nil)
  T.ok("two fifths of $4,000 are too little for the next one", item("bank", "purpose:home", "Borrow $60,000").why ~= nil, tostring(item("bank", "purpose:home", "Borrow $60,000").why))
  T.emit("bill", {from = "Leonida Homes", what = "mortgage: Bay Street 4", amount = 700}) T.wait(50) wipe()
  T.ok("a mortgage counts", T.need("C", "=more").mortgage() == 700 and tostring(item("bank", "purpose:home", "Borrow $30,000").why):find("With your mortgage", 1, true) == 1, item("bank", "purpose:home", "Borrow $30,000").why)
  T.ok("and is seen among the costs and the loans", item("bank", "loan", "Mortgage at Leonida Homes").right == "$700 a day" and item("bank", "house", "Mortgage").right == "$700", "")
  my().days = my().days + 3 T.ok("no bill for three days: it is paid off", T.need("C", "=more").mortgage() == 0, "$" .. T.need("C", "=more").mortgage())
  tap("bank", "purpose:home", "Borrow $10,000") tick(4) T.ok("paid into the account", bank() == 15000 and my().loan.kind == "home", "$" .. bank())
  T.emit("expense", {from = "home", what = "down payment", sum = 9000, kind = "home", free = true}) T.wait(20) T.ok("a home was bought: it was meant for that", my().loan.proof == true, "") my().loan = nil
end)

-- A hundred days: jobs, shops, bills, taxes, a loan, savings, the laundrette, things found and bought in the game itself, and five loads
-- of an older save. At each noon: the money at the start, the bookings and what the game itself moved make the wallet and the account.
T.case("the account book: a hundred days, to the dollar", function()
  start(3000, 20000) T.choose("Lifestyle", "Modest") T.set("nextCollect", 0)
  local real, cut = mods().ledger, {}                        -- the book of the test cannot be put back: what lies after a save is left out here
  T.fakeVh("ledger", function(q)
    q = q or {}
    if #cut == 0 then return real(q) end
    local ask = {} for k, v in pairs(q) do ask[k] = v end
    ask.max = 2000
    local out, s = {}, {cash = 0, bank = 0, tied = 0, unexplained = 0, count = 0, waits = 0}
    for _, e in ipairs((real(ask))) do
      local gone = false
      for _, c in ipairs(cut) do gone = gone or e.id > c[1] and e.id <= c[2] end
      if not gone then s[e.pot], s.count = s[e.pot] + e.sum, s.count + 1; if #out < (q.max or 50) then out[#out + 1] = e end end
    end
    return out, s
  end)
  local seed = 4711
  local function dice(n) seed = (seed * 1103515245 + 12345) % 2147483648; return seed // 65536 % n end
  math.random = function(a, b) if not a then return dice(1000) / 1000 end if not b then a, b = 1, a end return a + dice(b - a + 1) end
  local state = {matched = true, day = 1}
  T.fakeVh("save_state", function() return state end) loaded(state) my().gap = nil
  local function sums() local _, s = mods().ledger{max = 0} return s.cash, s.bank end
  local c0, b0 = sums()
  local base = {T.purse() - c0, bank() - b0}                 -- the money before all bookings
  local game, wrong, gaps, saved, worst = 0, 0, 0, nil, ""
  for d = 1, 100 do
    books("taxi", 200 + dice(900), "A fare")
    if d % 2 == 0 then local pay = 100 + dice(2000) books("harbour", pay, "A ship", "bank") T.emit("income", {from = "harbour", what = "A ship", sum = pay, kind = "wage"}) end
    if T.purse() > 300 then books("needs", -(5 + dice(60)), "Lunch") end
    local found = dice(400) - 150                            -- found, or bought in a shop of the game
    if T.purse() + found > 0 then T.purse(T.purse() + found) game = game + found end
    see()
    if d % 9 == 0 then T.emit("bill", {from = "Clinic", what = "a cast", amount = 300 + dice(900)}) T.wait(20) end
    if d % 6 == 0 and T.need("L", "=more").whyWash(500) == nil and T.purse() > 900 then T.need("L", "=more").wash(500 + dice(300)) end
    day() T.set("nextCollect", 0) tick(4)
    local c, b = sums()
    if T.purse() ~= base[1] + c + game or bank() ~= base[2] + b then
      wrong = wrong + 1
      if worst == "" then worst = string.format("day %d: %d and %d, the book says %d and %d", d, T.purse(), bank(), base[1] + c + game, base[2] + b) end
    end
    if my().gap then gaps = gaps + 1 my().gap = nil end
    if d % 20 == 7 then                                      -- saved here
      T.need("save")() local list = real{max = 1}
      saved = {cash = T.purse(), bank = bank(), game = game, id = list[1].id, mine = copy(mods().store.get(mine(), nil)), known = copy(mods().store.get("book_" .. T.need("who"), nil))}
    elseif d % 20 == 13 then                                 -- and loaded again: the money, the stores and the book of that moment
      cut[#cut + 1] = {saved.id, real{max = 1}[1].id}
      T.purse(saved.cash, saved.bank) game = saved.game
      load(copy(saved.mine)) mods().store.set("book_" .. T.need("who"), copy(saved.known)) manual() T.set("fresh", false)
      loaded(state)
    end
  end
  local _, s = mods().ledger{max = 0}
  T.ok("the book and the money agree every day", wrong == 0, wrong == 0 and s.count .. " bookings" or wrong .. " days wrong, " .. worst)
  T.ok("nothing was missing after any of the five loads", gaps == 0, gaps .. " questions")
  T.ok("what is tied up fits as well", s.tied == (my().wash and my().wash.sum or 0), "$" .. s.tied)
end)

-- L3-8: the minutes that were lived were written into the store every ten seconds, and each of these is the whole store of Better Life on the disk
T.case("the store is not written every ten seconds", function()
  start() calm_world() local count, real = 0, mods().store.set
  mods().store.set = function(k, v) if k == "lived" or k == "claim_lived" then count = count + 1 end return real(k, v) end T.later(function() mods().store.set = real end)
  T.set("lived", 0, "=more") T.set("claimLived", 0, "=more") T.wait(61000)
  T.ok("a minute of play: the two counters go on in memory", T.need("lived", "=more") >= 50 and T.need("claimLived", "=more") >= 40, T.need("lived", "=more") .. " s and " .. T.need("claimLived", "=more") .. " s")
  T.ok("and reach the store once a minute, not six times", count >= 1 and count <= 3, count .. " writes")
end)

-- the last one: switched off while the bank holds your money, and at the very moment it is taken
T.case("the counter of an insurance office", function()
  fresh() T.wait(100)
  T.mark() T.emit("counter_ask", {kind = "school"}) T.wait(60) T.ok("another counter is none of ours", T.sent("counter") == 0)
  T.emit("counter_ask", {kind = "insurance"}) T.wait(60)
  local _, c = T.sent("counter")
  local by = {} for _, i in ipairs(c and c.items or {}) do by[i.text] = i end
  T.ok("the same contracts as in the bank", by["Health insurance"] ~= nil and by["Car insurance"] ~= nil and by["Health insurance"].act ~= nil and by["Health insurance"].confirm ~= nil and by["Health insurance"].right == "off", c and #c.items)
  T.emit("counter_do", {from = "economy", act = "row:Health insurance"}) T.wait(60)
  T.ok("signed at the counter", my().insured == true and T.sent("counter_said") == 1 and select(2, T.sent("counter_said")).ok == true)
  T.emit("counter_do", {from = "economy", act = "row:Health insurance"}) T.wait(60) T.ok("and cancelled", not my().insured)
  T.emit("counter_do", {from = "economy", act = "row:Nothing"}) T.wait(60) T.ok("something else does nothing", T.sent("counter_said") == 2)
end)

T.case("bills that wait in other parts", function()
  start()
  T.ok("none at first", T.says("Bills that wait in other parts") == "none", T.says("Bills that wait in other parts"))
  T.emit("bills_waiting", {from = "hospital", count = 2, sum = 670}) T.emit("bills_waiting", {from = "injuries", count = 1, sum = 90}) T.emit("bills_waiting", "nonsense") T.emit("bills_waiting", {count = 3, sum = 5}) T.wait(60)
  T.ok("two parts say so: each with count and sum", T.says("Bills that wait in other parts") == "hospital: 2, $670 · injuries: 1, $90", T.says("Bills that wait in other parts"))
  T.ok("nothing of it is owed to Economy", owe() == 0, "$" .. owe())
  T.emit("bills_waiting", {from = "hospital", count = 1, sum = 300}) T.emit("bills_waiting", {from = "injuries", count = 0, sum = 0}) T.wait(60)
  T.ok("the newest word counts, and count 0 is off the row", T.says("Bills that wait in other parts") == "hospital: 1, $300", T.says("Bills that wait in other parts"))
  local ticks = vh.ticks T.fakeVh("ticks", function() return ticks() + 181000 end)
  T.ok("three minutes without a word: off the row", T.says("Bills that wait in other parts") == "none", T.says("Bills that wait in other parts"))
end)

T.case("switched off and on again", function()
  start(40, 50000)                                           -- too little to collect the bill
  T.press("Test: a bill of $25") my().score = 711 my().put.savings = 300
  T.toggle("A freeze takes your bank balance", true) T.press("Test: freeze the account") tick(8)
  T.ok("the bank holds it", bank() == 1 and my().held == 49999, "$" .. bank())
  T.set("lived", 100, "=more") T.set("claimLived", 300, "=more")
  T.part("economy", false)
  T.ok("switched off: nobody keeps your money", bank() == 50000, "$" .. bank())
  T.ok("and what is invested is named: it stays, and stands still", T.told("$300 in deposits and shares stay yours"), T.notices())
  local function kept(key) return vh.store.get("economy." .. key, nil) or vh.store.get(key, 0) end      -- the part is out of memory while it is off: its store is read from here
  T.ok("and the minutes that were lived are kept to the second", kept("lived") == 100 and kept("claim_lived") == 300, tostring(kept("lived")))
  T.part("economy", true) manual()
  T.ok("bills, score and investments are remembered", owe() == 25 and my().score == 711 and my().put.savings == 300, "$" .. owe() .. ", score " .. my().score)
  T.press("End the investigation now") tick(8) T.ok("the account is as before", bank() == 50000 and my().held == 0, "$" .. bank())
  T.press("Test: freeze the account")
  for _ = 1, 10 do if not T.need("moving") then tick() end end
  T.ok("the money has just left the account", bank() == 1 and T.need("moving") ~= nil and my().held == 0, "$" .. bank())
  T.part("economy", false) T.part("economy", true) manual()
  T.press("End the investigation now") tick(8)
  T.ok("switched off at that moment: it is not lost", bank() == 50000, "$" .. bank())
  wipe() T.emit("bill", {from = "Clinic", what = "a cast", amount = 1000}) T.wait(100)
  tap("bank", oldest(), "Pay from the account") T.ok("a transfer is on its way", bank() == 49000 and owe() == 1000, "$" .. bank())
  T.part("economy", false) T.part("economy", true) manual() tick(4)
  T.ok("switched off meanwhile: the bill is paid", owe() == 0 and bank() == 49000, "$" .. owe() .. " open, account $" .. bank())
  my().held = 3000000 T.part("economy", false) T.ok("switched off with three millions held: two come at once", bank() == 2049000, "$" .. bank())
  T.part("economy", true) manual() T.ok("and only they count as given back", my().returned == 2000000 and my().held == 1000000, "$" .. my().returned)
  tick(8) T.ok("the last one comes when it is on again", bank() == 3049000 and my().held == 0, "$" .. bank())
  my().held = 500 T.fakeVh("bank_add", function() return false, "Bank: account not readable right now" end) T.mark()
  T.part("economy", false) T.ok("it can't be paid back now: it says so", T.told("$500 could not be paid back yet"), T.notices())
  T.part("economy", true) manual() T.ok("and it is not forgotten", my().held == 500, "$" .. my().held) my().held = 0
  -- L3-6: after a load the menu ends every mod and starts it with the store of that save. The money the bank held in the game before
  -- the load was then paid into the account of the save that was loaded, and that account had never lost it.
  mods().bank_add = nil T.fakeVh("bank_add", vh.bank_add) T.purse(40, 50000) see() T.press("Test: freeze the account") tick(8)
  T.ok("held again", bank() == 1 and my().held == 49999, "$" .. bank())
  -- since 2026-12-26 the menu says why a mod ends
  T.purse(40, 50000) T.mark()
  for _, why in ipairs({"load", "undo", "fresh"}) do T.need("ended")(why)
    T.ok("ended by a load (" .. why .. "): nothing is paid into the save that was loaded, and nothing said", bank() == 50000 and my().held == 49999 and not T.told("Bank:") and not T.told("Economy is off"), "$" .. bank() .. "; " .. T.notices()) end
  T.emit("player_spawned", {}) T.wait(100) T.mark() T.need("ended")(nil)      -- a menu from before that: the guess
  T.ok("a menu that says nothing: not just after a new body, as before", bank() == 50000 and my().held == 49999 and not T.told("could not be paid back"), "$" .. bank() .. "; " .. T.notices())
  local held = my().held T.purse(40, 1) T.emit("player_spawned", {why = "death"}) T.wait(100) T.mark() T.need("ended")("off")
  T.ok("switched off just after you came back to life: paid at once", bank() == 1 + held and my().held == 0, "$" .. bank() .. "; " .. T.notices())
  my().held, my().took = held, held T.purse(40, 1) T.part("economy", false)
  T.part("economy", true) manual() tick(8) T.ok("and the money is there once", bank() + my().held == 50000, "$" .. bank() + my().held)
  T.press("End the investigation now") tick(8) T.ok("free again", bank() == 50000 and my().held == 0, "$" .. bank())
end)
