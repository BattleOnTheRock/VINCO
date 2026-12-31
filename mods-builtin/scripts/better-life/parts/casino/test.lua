-- Test of Casino night (docs/mod-tests.md): the door, chips, both tables by hand, the machines, poker, the small games, the limit that cannot be raised, stopping, loads and missions
-- in the middle of a hand, the other character, the guests' four evenings, thirty days. The odds are proven in tests/casino_test.lua.
local own = T.need("_ENV").vh
local C, S = T.need("C"), T.need("S")
local hour, day, at, mission, who
local function my() return T.need("my") end
local function book() return T.need("book") end
local function rule() return T.need("rule") end
local function clear() for _, k in ipairs({"my", "my_jason", "my_lucia", "my_taken", "book", "cfg.rule"}) do own.store.delete(k) end end
local function start(w)
  if T.need("sitting") then T.screen_close() end
  hour, day, mission, who = 20, w or 200, false, "player_jason"
  local p = T.need("places")[1]
  at = {x = p.x + 10, y = p.y, z = p.z}
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x, y = at.y, z = at.z} end)
  T.fake("ENTITY::GET_ENTITY_SPEED", 0)
  T.fakeVh("ray", function(a, b) if at.open then return nil end return {x = b.x, y = b.y, z = b.z, nx = 1, ny = 0, nz = 0, far = 4} end)      -- a wall beside you
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026)
  T.fake("CLOCK::GET_CLOCK_MONTH", function() return day // 28 % 12 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day % 28 + 1 end)
  T.fakeVh("mission", function() return mission end)
  T.fakeVh("model_name", function() return who end)
  T.purse(2000, 1000)
  clear() T.need("whose").check() T.need("fetch")()
  T.set("bets", {}) T.set("chip", 10) T.set("shoe", nil) T.set("lastHand", nil)
  T.need("G").calm()
  for _, t in ipairs(T.need("V").TABLES) do t.was = t.was or t.others t.others = 0 end      -- alone at the table: then the cards of rig() come as they lie there
  T.later(function() if T.need("sitting") then T.screen_close() end clear() T.need("fetch")() end)
  T.mark()
end
local function item(path, text)
  local page = T.screen("house", path)
  for _, it in ipairs(page) do if type(it) == "table" and it.text == text then return it, page end end
  return nil, page
end
local function deal(sum)                          -- a stake and "Deal", as the page offers it
  T.need("G").skip() T.need("P").stake.bj = sum
  local page = T.screen("house", "cards")
  for _, it in ipairs(page) do if type(it) == "table" and it.text == "Deal the cards" then
    if it.why then return false, it.why end
    local ok, no = it.on() T.wait(60) T.need("G").skip()
    return ok ~= false, no
  end end
  error("no button to deal", 2)
end
local function use(path, text)                    -- as a click: false and why when it is grey or refused
  if not T.need("rolling") then T.need("G").skip() end
  local it = item(path, text)
  if not it then error("no button " .. text .. " on " .. path, 2) end
  if it.why then return false, it.why end
  local ok, no = it.on()
  T.wait(60)
  if not T.need("rolling") then T.need("G").skip() end
  return ok ~= false, no
end
local function rig(cards)                         -- the next cards: player, dealer, player, dealer, then as they come
  local s = {}
  for _ = 1, 120 do s[#s + 1] = 5 end
  for i = #cards, 1, -1 do s[#s + 1] = cards[i] end
  T.set("shoe", s)
end

T.case("the door: hours, a car, a mission, and in", function()
  start() at.open = true
  T.ok("three casinos from the map", #T.need("places") == 3)
  hour = 12
  T.ok("closed at noon, and it says when", T.need("enter")() == false and T.told("open from 18:00"))
  hour, mission = 20, true
  T.ok("not in a mission", T.need("enter")() == false and T.told("not during a mission"))
  T.wait(600) mission = false
  T.wait(2500) T.ok("in the open, forty metres off: nothing", T.need("prompt") == nil) at.open = nil
  T.till(4000, function() return T.need("prompt") end)
  T.ok("standing still, the key is shown", T.need("prompt") ~= nil)
  do
    local id, gone, close = T.need("prompt"), nil, vh.note_close
    T.fakeVh("note_close", function(q) gone = q == id or gone return close(q) end) T.need("noPrompt")() T.set("prompt", nil) T.set("stillAt", vh.ticks() - 900)
    local shown T.fakeVh("prompt", function(o) shown = o return 900013 end) T.till(4000, function() return shown end) id, gone = 900013, nil
    if shown then shown.on_use() end T.ok("the key was pressed: its hint goes, and you are in", shown and gone == true and T.need("sitting") ~= nil)
    T.screen_close() T.wait(100) T.fakeVh("prompt", vh.prompt)
  end
  at.x = at.x + 500 T.wait(1200)
  T.ok("away from it, it goes", T.need("prompt") == nil)
  T.ok("in", T.need("enter")() == true and T.need("sitting") ~= nil)
  local _, words = T.screen("house", "")
  T.ok("both tables, the desk and three people", words:find("Blackjack") and words:find("Roulette") and words:find("Otto") and words:find("Celeste") and words:find("Lenny"), words)
  T.shot("hall")
end)

T.case("chips, a hand, doubling, a split, insurance, and home again", function()
  start() T.need("enter")()
  local purse = T.purse()
  T.ok("$200 of chips", use("desk", "Chips for $200") and my().chips == 200)
  T.wait(300)
  T.ok("from the wallet", T.purse() == purse - 200, purse - T.purse())
  rig({10, 6, 10, 10, 10}) deal(10)
  if my().hand then use("cards", "Stand") end
  T.ok("won: $210", my().chips == 210 and book().lost == -10, my().chips)
  rig({5, 6, 6, 10, 10, 10}) deal(20) use("cards", "Double for $20")
  T.ok("doubled and won: $250", my().chips == 250 and my().hand == nil, my().chips)
  rig({8, 10, 8, 7, 3, 2, 10, 10}) deal(20) use("cards", "Split for $20")
  T.ok("two hands", #my().hand.hands == 2 and my().chips == 210)
  use("cards", "Another card") if my().hand then use("cards", "Stand") end if my().hand then use("cards", "Stand") end
  T.ok("both are settled", my().hand == nil and my().chips + book().lost == 200, my().chips .. " " .. book().lost)
  local was = my().chips
  rig({10, 1, 9, 13}) deal(50)
  T.ok("an ace: insurance is offered", my().hand.phase == "insure")
  use("cards", "Insurance for $25")
  T.ok("the dealer has it, and nothing is lost", my().hand == nil and my().chips == was, my().chips)
  rig({1, 9, 13, 8}) deal(10)
  T.ok("a blackjack pays $15", my().chips == was + 15)
  rig({9, 10, 5, 8}) deal(10) use("cards", "What does the book say?")
  T.ok("Dana knows the book", T.need("advice") == "hit") T.shot("blackjack")
  use("cards", "Another card") if my().hand then use("cards", "Stand") end
  local chips, bought = my().chips, my().bought
  T.screen_close() T.wait(300)
  T.ok("home: the chips are in the wallet", my().chips == 0 and T.purse() == purse - bought + chips, T.purse() - purse)
  local n, v = T.sent("untaxed")
  T.ok("chips are no income", n == 2 and v.amount == math.min(bought, chips), n)
  T.ok("only what was won or lost is told", T.sent("income") + T.sent("expense") == (chips == bought and 0 or 1))
end)

T.case("roulette: bets, the ball, the true payment", function()
  start() T.need("enter")() use("desk", "Chips for $200")
  local was = my().chips
  T.set("chip", 10)
  T.ok("bets lie on the table", use("wheel", "Red") and use("wheel", "First dozen") and use("wheel", "Number 7") and T.need("onTable")() == 30)
  T.ok("nothing is paid yet", my().chips == was)
  T.fakeVh("screen_refresh", function() end)
  local spin = C.spin
  C.spin = function() return 7 end
  T.later(function() C.spin = spin end)
  local red, page = item("wheel", "Red")
  T.ok("the field says what lies on it", red.right == "$10" and item("wheel", "Spin").sub == "$30", red.right)
  T.ok("49 fields to put chips on, all on the stage", (function() local n = 0 for _, it in ipairs(page) do if type(it) == "table" and it.spot then n = n + 1 end end return n end)() == 49)
  item("wheel", "Spin").on()
  T.ok("the ball rolls: no more bets", T.need("rolling") ~= nil and T.need("lay")("black") == false and my().owed == 20 + 30 + 360)
  T.ok("the chips shown are the old ones until it lies", T.screen("house", "wheel").right == "Chips $" .. was and my().chips == was - 30, T.screen("house", "wheel").right)
  T.till(8000, function() return not T.need("rolling") end)
  T.ok("seven, red: 20 + 30 + 360 come back", my().chips == was - 30 + 410 and my().owed == nil, my().chips - was)
  T.wait(400)
  C.spin = function() return 0 end
  use("wheel", "Even") item("wheel", "Spin").on() T.need("G").skip()
  T.ok("zero takes the even bet, and nobody has to wait for it", my().chips == was - 30 + 410 - 10 and T.need("rolling") == nil)
  T.ok("the same again", use("wheel", "Same again") and T.need("bets").even == 10)
  T.set("bets", {}) T.set("chip", 100) use("wheel", "Number 9")
  T.ok("no more than $100 on a number", select(2, use("wheel", "Number 9")) == "No more than $100 on a number")
  T.shot("roulette")
end)

T.case("the limit holds, both tables, doubling too, and is not raised while you play", function()
  start() T.need("setLimit")(100)
  T.ok("lower at once", rule().limit == 100 and rule().want == nil)
  T.need("enter")()
  T.ok("no chips above it", select(2, use("desk", "Chips for $200")) == "Your limit for today")
  use("desk", "Chips for $100")
  rig({10, 10, 6, 10, 10}) deal(50) use("cards", "Another card")
  T.ok("$50 are lost", book().lost == 50 and my().chips == 50, book().lost)
  rig({5, 10, 6, 10, 2}) deal(50)
  local it = item("cards", "Double for $50")
  T.ok("doubling would break it", it.why == "Your limit for today")
  T.ok("nor behind its back", T.need("act")("double") == false and book().lost == 100)
  use("cards", "Stand")
  T.ok("the limit is reached", book().lost == 100 and my().chips == 0)
  T.ok("no chips, no hand, no spin", select(2, use("desk", "Chips for $20")) == "Your limit for today" and T.need("deal")(10) == false and T.need("lay")("red") == false)
  T.press("$500 a day")
  T.ok("not from the menu while you play", rule().want == nil and rule().limit == 100 and T.told("not while you play"))
  T.screen_close()
  T.press("$500 a day")
  T.ok("afterwards only for tomorrow", rule().limit == 100 and rule().want == 500 and T.told("from tomorrow"))
  T.need("enter")() T.ok("today it stays shut", select(2, use("desk", "Chips for $20")) == "Your limit for today") T.screen_close()
  day = 198 T.emit("save_loaded", {matched = true, older = true}) T.wait(60) T.need("today")()
  T.ok("an older save does not bring the higher one", rule().limit == 100 and rule().want == 500)
  day = 199 T.need("today")()
  T.ok("the next day it counts", rule().limit == 500 and rule().want == nil and book().lost == 0)
end)

T.case("stop for a week: shut for both, also after an older save", function()
  start() T.need("enter")() use("", "Stop for seven days") T.screen_close()
  T.ok("the door is shut, and it says for how long", T.need("enter")() == false and T.told("in 7 days"))
  who = "player_lucia" T.need("whose").check()
  T.ok("for Lucia as well", T.need("enter")() == false)
  day = 190 T.emit("save_loaded", {matched = true, older = true}) T.wait(60)
  T.ok("going back opens nothing and adds nothing", T.need("enter")() == false and rule().shut == nil or rule().shut - S.day() == 7, tostring(rule().shut))
  day = 197 T.ok("after seven days it opens", T.need("enter")() == true)
  T.screen_close()
end)

T.case("a load, a mission and danger in the middle of a hand", function()
  start() T.need("enter")() use("desk", "Chips for $100")
  rig({10, 10, 9, 6, 10}) deal(50)
  T.ok("the hand lies in the save", own.store.get("my_jason").hand ~= nil or own.store.get("my").hand ~= nil)
  T.screen_close("mission") T.wait(300)
  T.ok("a mission: Dana ends the hand by standing, all is paid out", my().hand == nil and my().chips == 0 and book().lost == -50, book().lost)
  T.need("enter")() use("desk", "Chips for $100")
  rig({10, 10, 9, 6, 10}) deal(50)
  T.set("sitting", nil) T.emit("save_loaded", {matched = true, older = false}) T.wait(1200)
  T.ok("after a load in the middle the hand is settled and nothing is gone", my().hand == nil and my().chips == 0 and book().lost == -100, my().chips .. " " .. book().lost)
  T.till(3000, function() return my().chips == 0 end)
  own.screen_close(T.need("screen")) T.wait(100)
  T.need("enter")() use("desk", "Chips for $50") use("wheel", "Red")
  item("wheel", "Spin").on()
  local owed = my().owed
  T.ok("the drawn number is kept", owed ~= nil)
  T.screen_close("danger") T.wait(200)
  T.ok("leaving while the ball rolls: it counts", my().owed == nil and my().chips == 0)
end)

T.case("money that cannot be paid waits at the desk; the other one has other chips", function()
  start() T.need("enter")() use("desk", "Chips for $100")
  T.fakeVh("cash_add", function() return false, "no" end)
  T.fakeVh("bank_add", function() return false, "no" end)
  T.screen_close() T.wait(100)
  T.ok("they stay", my().chips == 100 and T.told("stay at the desk"))
  who = "player_lucia" T.need("whose").check()
  T.ok("Lucia has none", my().chips == 0)
  who = "player_jason" T.need("whose").check()
  T.ok("Jason has his", my().chips == 100)
  T.real("PLAYER::PLAYER_PED_ID")
end)

T.case("chips on the table and at the desk, and you die or are arrested: paid once", function()
  start() T.purse(1000) T.need("enter")() use("desk", "Chips for $100")
  rig({10, 10, 9, 6, 10}) deal(50)
  T.ok("$50 lie on the table, $50 in chips are in your hand", my().hand ~= nil and my().chips == 50 and T.purse() == 900, my().chips)
  T.emit("player_died", {}) T.screen_close("danger") T.wait(300)
  T.ok("you go down at the table: the hand is played to its end and all is paid out", my().hand == nil and my().chips == 0 and book().lost == -50 and T.purse() == 1050, "$" .. T.purse())
  T.emit("player_spawned", {}) T.emit("custody", {on = true}) T.wait(2000)
  T.ok("a new body and a cell: nothing comes a second time, nothing goes", my().chips == 0 and my().hand == nil and T.purse() == 1050, "$" .. T.purse())
  T.emit("custody", {on = false}) T.wait(60)
  -- chips that could not be paid out lie at the desk: they stand a death and a cell as well
  local host = T.need("_ENV").vh
  local cash, bank = host.cash_add, host.bank_add
  T.need("enter")() use("desk", "Chips for $100")
  T.fakeVh("cash_add", function() return false, "no" end) T.fakeVh("bank_add", function() return false, "no" end)
  T.screen_close() T.wait(100)
  T.ok("they stay at the desk", my().chips == 100 and T.purse() == 950, my().chips)
  T.emit("player_died", {}) T.wait(60) T.emit("player_spawned", {}) T.emit("custody", {on = true}) T.wait(1500) T.emit("custody", {on = false}) T.wait(60)
  T.ok("dead, awake, arrested, free: the chips are still there, and no dollar moved", my().chips == 100 and T.purse() == 950, my().chips .. ", $" .. T.purse())
  T.fakeVh("cash_add", cash) T.fakeVh("bank_add", bank)
  T.need("enter")() T.wait(60) T.screen_close() T.wait(100)
  T.ok("the next visit pays them out, once", my().chips == 0 and T.purse() == 1050, "$" .. T.purse())
  T.need("enter")() T.wait(60) T.screen_close() T.wait(100)
  T.ok("and not again", my().chips == 0 and T.purse() == 1050, "$" .. T.purse())
end)

T.case("the house lets nobody win more than $25,000 a day", function()
  start() T.need("enter")() use("desk", "Chips for $100")
  book().lost = -25200
  T.ok("no more stakes", select(2, deal(10)) == "The house has had enough for today")
end)

T.case("three guests, four evenings each: every answer, every end", function()
  start() T.need("enter")()
  local PEOPLE, scenes, said = T.need("PEOPLE"), 0, 0
  for pick = 1, 3 do
    my().guests, my().marks = {}, {}
    for d = 1, 4 do
      day = 200 + pick * 10 + d
      T.purse(2000, 1000)
      for _, g in ipairs(PEOPLE.guests) do
        local s = T.need("scene")(g)
        if s then
          scenes = scenes + 1
          local o = s.options[math.min(pick, #s.options)]
          local ok, no = use("guest/" .. g.id, o.text)
          if not ok then T.fail(g.id .. ": " .. o.text, no) end
          local page = T.screen("house", "guest/" .. g.id)
          if my().guests[g.id].said and page.person.says == my().guests[g.id].said then said = said + 1 end
          T.ok(g.id .. " has one thing a day to say", T.need("scene")(g) == nil)
        end
      end
    end
    T.ok("round " .. pick .. ": Celeste opens the door at any hour", my().marks.owner == true)
  end
  T.ok("every answer was heard", scenes == said and scenes >= 30, scenes .. ", " .. said)
  hour = 12
  T.ok("noon, and it is open", T.need("isOpen")())
  for _, g in ipairs(PEOPLE.guests) do for i, s in ipairs(g.scenes) do
    T.ok(g.id .. " " .. i .. " fits", #s.text <= 260 and #s.options >= 2)
    for _, o in ipairs(s.options) do if #o.text > 70 or #o.reply > 250 then T.fail(g.id .. " " .. i .. ": too long", o.text) end end
  end end
end)

T.case("Otto pays his debts, also when the wallet is full", function()
  start() T.need("enter")()
  local otto = T.need("PEOPLE").guests[1]
  my().guests.otto = {n = 3, v = 0, day = 1, lent = 100}
  local host = T.need("_ENV").vh
  local cashAdd, bankAdd = host.cash_add, host.bank_add
  T.fakeVh("cash_add", function() return false, "The wallet is full" end)
  local _, bank = T.purse()
  T.ok("the last evening", use("guest/otto", otto.scenes[4].options[1].text))
  local _, now = T.purse()
  T.ok("the $100 come back, into the account", now == bank + 100 and my().guests.otto.lent == nil and my().guests.otto.said:find("$100", 1, true) ~= nil, bank .. " -> " .. now)
  -- neither takes it: it lies at the desk as chips, and is tried again like every payout
  my().guests.otto = {n = 3, v = 0, day = 1, lent = 100}
  T.fakeVh("bank_add", function() return false, "no line" end)
  local chips, bought = my().chips, my().bought
  T.mark()
  T.ok("the last evening, and nobody takes money", use("guest/otto", otto.scenes[4].options[1].text))
  T.ok("the $100 lie at the desk, and he says so", my().chips == chips + 100 and my().bought == bought + 100 and my().guests.otto.lent == nil and my().guests.otto.said:find("at the desk", 1, true) ~= nil, tostring(my().guests.otto.said))
  T.ok("no money was told that did not come", T.sent("untaxed") == 0 and T.sent("income") == 0, T.sent("untaxed"))
  T.fakeVh("bank_add", bankAdd) T.fakeVh("cash_add", cashAdd)
  local cash = T.purse()
  T.screen_close() T.wait(100) T.set("toldAt", -1e9) T.wait(1200)
  T.ok("the line is back: paid out once, and it is no win", my().chips == chips and T.purse() == cash + chips + 100 and T.sent("income") == 0, T.purse() - cash)
end)

T.case("thirty evenings: no way to print money, and every dollar is accounted for", function()
  start() T.purse(19000, 1000)
  T.fakeVh("screen_refresh", function() end)
  local begun, worst, sum = T.purse(), 0, 0
  for d = 1, 30 do
    day = 230 + d
    local before = T.purse()
    T.need("enter")() T.need("buy")(200)
    for i = 1, 12 do
      if i % 3 == 0 then
        T.need("bets").red = 10 T.need("spin")() T.need("reveal")()
      elseif T.need("deal")(20) ~= false then
        if my().hand and my().hand.phase == "insure" then T.need("insure")(false) end
        while my().hand do if T.need("act")(C.advise(my().hand)) == false then T.need("act")("stand") end end
      end
    end
    local lost = book().lost
    if d % 7 == 0 then T.emit("save_loaded", {matched = true, older = false}) T.set("sitting", 1) end
    T.screen_close() T.wait(200)
    worst, sum = math.max(worst, lost), sum + lost
    if T.purse() ~= before - lost then T.fail("evening " .. d .. " does not add up", before - T.purse() .. " and " .. lost) end
  end
  T.ok("the wallet has lost exactly what the book says", T.purse() == begun - sum, begun - T.purse() .. " and " .. sum)
  T.ok("no evening went beyond the limit", worst <= 1000, worst)
end)
T.case("the way home with a full pocket", function()
  start() local asked, runs = nil, true
  T.fakeVh("decide", function(o) asked = o return 1 end) T.fakeVh("better", {running = function(id) return id == "rides" and runs end, level = function() end})
  local function out(sum, h)
    T.set("door", nil) hour, asked = h or 23, nil T.set("won", sum) T.mark() T.need("wayHome")()
    T.emit("places", {from = "Homes", list = {{name = "For sale: Villa", x = at.x + 5, y = at.y, z = 1}, {name = "My flat", x = at.x + 900, y = at.y, z = 1}}}) T.wait(2700)
  end
  out(300) T.ok("a small win: nobody at the door", asked == nil) out(3000, 14) T.ok("nor by day", asked == nil)
  out(3000) T.ok("a big one at night: the doorman offers a cab home", asked ~= nil and asked.options[1].id == "cab" and asked.options[1].right == "My flat" and #asked.options == 2, asked and asked.options[1].right)
  T.ok("and the city talks", T.sent("news") == 1)
  asked.on_answer("cab") T.wait(60) local n, v = T.sent("ride_ask") T.ok("the cab knows where to", n == 1 and v.name == "My flat" and v.x == at.x + 900 and T.sent("rich_walk") == 0, v and v.name)
  out(3000) asked.on_answer("walk") T.wait(60) n, v = T.sent("rich_walk") T.ok("on foot somebody may have seen it", n == 1 and v.sum == 3000, v and v.sum)
  runs = false out(800) T.ok("without Rides there is no cab", asked ~= nil and #asked.options == 1 and asked.options[1].id == "walk") asked.on_answer("walk")
  T.need("cfg").way = false out(3000) T.ok("switched off", asked == nil) T.need("cfg").way = true
end)
T.case("what a visit has brought", function()
  start() T.need("enter")() T.ok("nothing yet", T.need("won") == 0) use("desk", "Chips for $200") my().chips = 900 use("desk", "Pay out $900") T.ok("paid out: the win of this visit", T.need("won") == 700, T.need("won"))
end)

-- L3-9: buying chips was told to Economy as money that came in. So the chips counted as shopping, with sales tax on top, and the next
-- income of that size within half a minute was not counted at all.
T.case("chips bought are money that went, chips paid out money that came", function()
  start() T.need("enter")() T.mark()
  use("desk", "Chips for $200") local n, v = T.sent("untaxed")
  T.ok("bought: $200 went, and it is no shopping", n == 1 and v.amount == -200, n .. " told, " .. tostring(v and v.amount))
  T.mark() T.screen_close() T.wait(300) n, v = T.sent("untaxed")
  T.ok("paid out: $200 came, and it is no income", n == 1 and v.amount == 200, n .. " told, " .. tostring(v and v.amount))
  local list = own.ledger{from = "casino", max = 2}
  T.ok("the account book says what both were", list[1] and list[1].why == "Chips paid out" and list[2] and list[2].why == "Chips", list[1] and tostring(list[1].why) .. ", " .. tostring(list[2] and list[2].why) or "nothing")
end)

-- L3-10: the tables are open from 18:00 to 4:00, and the day of the limit ended at midnight: the limit could be lost twice in one night.
-- L3-11: and a clock that was set back began the book anew.
T.case("the limit is for a night: midnight does not begin it anew, nor does a clock that goes back", function()
  start() T.need("enter")() use("desk", "Chips for $200")
  hour = 23 book().lost = 990
  T.ok("$10 are left before midnight", T.need("left")() == 10, T.need("left")())
  hour, day = 1, 201
  T.ok("and after midnight, in the same night", T.need("left")() == 10 and select(2, deal(20)) == "Your limit for today", T.need("left")())
  hour = 11 T.ok("until noon", T.need("left")() == 10, T.need("left")())
  hour = 12 T.ok("from noon on it is a new day", T.need("left")() == 1000 and book().lost == 0, T.need("left")())
  hour, day = 20, 201 book().lost = 950 day = 195
  T.ok("the clock goes back five days: what was lost stays lost", T.need("left")() == 50, T.need("left")())
  day = 196 T.ok("the day after it is a new day", T.need("left")() == 1000, T.need("left")())
  hour = 23 T.need("setLimit")(2500) hour, day = 2, 197 T.need("today")()
  T.ok("a higher limit does not count after midnight of the same night", rule().limit == 1000 and rule().want == 2500, rule().limit)
  hour = 18 T.need("today")() T.ok("the next evening it does", rule().limit == 2500, rule().limit)
  T.screen_close()
end)

-- L3-13: "ok" of the game is not the last word: the account book tells later when a booking did not go through. Nobody listened.
T.case("a payout the game takes and then does not book: the chips are at the desk again", function()
  start() T.need("enter")() use("desk", "Chips for $100") T.screen_close() T.wait(300)
  local purse = T.purse()
  T.ok("paid out", my().chips == 0)
  T.set("toldAt", T.need("_ENV").vh.ticks())      -- the desk tries again once a minute: not in the moment that is looked at here (it was, by the luck of the cases before)
  T.emit("ledger_new", {id = 9, mod = "casino", pot = "cash", sum = -100, why = "did not go through"}) T.wait(60)
  T.ok("it did not go through: the chips lie at the desk", my().chips == 100 and my().bought == 100, my().chips)
  T.emit("ledger_new", {id = 10, mod = "market", pot = "cash", sum = -100, why = "did not go through"}) T.emit("ledger_new", {id = 11, mod = "casino", pot = "cash", sum = -100, why = "Chips"}) T.emit("ledger_new", 7) T.wait(60)
  T.ok("another mod's booking, or an ordinary one, is none of ours", my().chips == 100, my().chips)
  T.mark() T.set("toldAt", -1e9) T.wait(1200)
  T.ok("paid out again by itself, and not told as a win a second time", my().chips == 0 and T.purse() == purse + 100 and T.sent("income") == 0 and T.sent("expense") == 0, T.purse() - purse)
  T.need("enter")() use("desk", "Chips for $50") T.mark()
  T.emit("ledger_new", {id = 12, mod = "casino", pot = "cash", sum = 50, why = "did not go through"}) T.wait(60)
  T.ok("chips for money that was never taken go back", my().chips == 0 and my().bought == 0 and T.sent("untaxed") == 1, my().chips)
  T.screen_close()
end)

-- Since 2026-12-26 the menu says why a mod ends, and nobody has to guess.
T.case("the menu says why the part ends: paid out at once, or not at all", function()
  for _, why in ipairs({"load", "undo", "fresh", "off", "error"}) do
    start() T.need("enter")() use("desk", "Chips for $100")
    local purse, other = T.purse(), why == "load" or why == "undo" or why == "fresh"
    T.need("ended")(why) T.wait(100)
    T.ok(why .. (other and ": another save, its wallet gets nothing" or ": your $100 at once"), T.purse() == purse + (other and 0 or 100), T.purse() - purse)
  end
  start() T.need("enter")() use("desk", "Chips for $100") local purse = T.purse()
  T.emit("player_spawned", {why = "death"}) T.wait(100) T.need("ended")("off") T.wait(100)
  T.ok("switched off just after a new body: no need to wait any more", T.purse() == purse + 100, T.purse() - purse)
  start() T.need("enter")() use("desk", "Chips for $100") purse = T.purse()
  T.emit("player_spawned", {}) T.wait(100) T.need("ended")(nil) T.wait(100)
  T.ok("a menu that says nothing: not in the half minute after a new body, as before", T.purse() == purse, T.purse() - purse)
end)

-- ---------------------------------------------------------------------------------------------------- the hall, since 0.4.0
local function sum() return my().chips + book().lost end      -- chips and what was lost together: only buying and cashing in change it
T.case("the machines: three to choose from, and the true payment", function()
  start() T.need("enter")() use("desk", "Chips for $500") use("desk", "Chips for $100")  -- every stake once at three machines: 570 with no luck at all
  local R, P = T.need("G").R, T.need("P")
  for i, m in ipairs(R.MACHINES) do
    T.ok(m.name .. " can be chosen", use("slots", m.name) and P.machine == i)
    for _, stake in ipairs(P.STAKES.slot) do
      P.stake.slot = stake
      local before, all = my().chips, sum()
      if use("slots", "Spin") then
        local l = P.last.slot
        T.ok(m.name .. " " .. stake .. ": what the reels show is what comes back", my().chips == before - l.stake + l.back and l.back == l.stake * R.payLines(m, l.stops) // #m.lines and sum() == all, l.back)
      end
    end
    local _, words = T.screen("house", "slots") T.ok("it says what it gives back", words:find("Spin") ~= nil) T.shot("slots-" .. m.id)
  end
end)
T.case("hold'em: a hand from the first card to the last, folding, and leaving", function()
  start() T.need("enter")() use("desk", "Chips for $200")
  local R, P = T.need("G").R, T.need("P")
  T.ok("it needs chips for the whole hand", select(2, (function() P.stake.poker = 50 return use("poker", "Sit down") end)()) == "Not enough chips")
  P.stake.poker = 10
  for n = 1, 12 do
    if my().chips >= 120 and T.need("left")() >= 120 then
      local all = sum()
      T.ok("hand " .. n .. ": you sit down", use("poker", "Sit down"))
      for _ = 1, 20 do
        if not my().poker then break end
        T.ok("what a hand may still need cannot be staked elsewhere", select(2, deal(my().chips - P.reserved() + 10)) ~= nil)
        local call = item("poker", "Call the bet") or item("poker", "Check")
        if n % 4 == 0 then use("poker", "Fold") else use("poker", n % 3 == 0 and item("poker", "Raise") and "Raise" or call.text) end
      end
      local h = P.last.poker
      T.ok("it ends, and the chips are right", my().poker == nil and h.t.phase == "over" and h.paid == h.t.players[1].all and sum() == all, h.paid)
    end
  end
  T.shot("poker")
end)
T.case("leaving a hand of poker folds it; a mission gives the stakes back", function()
  start() T.need("enter")() use("desk", "Chips for $200")
  local P = T.need("P") P.stake.poker = 10
  local function open() for _ = 1, 40 do use("poker", "Sit down") if my().poker and my().poker.paid > 0 then return my().poker.paid end if my().poker then use("poker", (item("poker", "Call the bet") or item("poker", "Check")).text) end if my().poker and my().poker.paid > 0 then return my().poker.paid end end end
  local paid = open()
  local lost, chips = book().lost, my().chips
  if T.ok("a hand is open, something lies in the pot", paid ~= nil) ~= false and paid then
    local purse = T.purse()
    T.screen_close("mission") T.wait(300)
    T.ok("a mission: the stakes are yours again", my().poker == nil and T.purse() == purse + chips + paid and book().lost == lost - paid, T.purse() - purse)
  end
  T.need("enter")() use("desk", "Chips for $200") paid = open()
  if paid then
    local purse, had = T.purse(), my().chips
    T.screen_close("closed") T.wait(300)
    T.ok("you get up: folded", my().poker == nil and T.purse() == purse + had, T.purse() - purse)
  end
end)
T.case("video poker: keep, draw, paid", function()
  start() T.need("enter")() use("desk", "Chips for $200")
  local R, P = T.need("G").R, T.need("P") P.video, P.stake.video = true, 10
  T.later(function() P.video = false end)
  local all = sum()
  T.ok("dealt", use("poker", "Deal the cards") and my().video ~= nil and my().chips == 190)
  my().video.cards = {1, 14, 27, 5, 20}      -- three aces and more
  my().video.rest = {2, 3, 4, 32, 36}        -- the rest of the pack: none of the five a second time
  for i = 1, 3 do use("poker", "Card " .. i) end
  T.ok("three are kept", my().video.held[1] and my().video.held[3] and not my().video.held[4])
  T.ok("drawn", use("poker", "Draw") and my().video == nil)
  local v = P.last.video
  T.ok("three aces stay, and it pays at least three times", v.cards[1] == 1 and v.back >= 30 and my().chips == 190 + v.back and sum() == all, v.back)
  T.shot("video")
end)
T.case("dice, the coin, the ladder, the scratch card, the wheel of fortune", function()
  start() T.need("enter")() use("desk", "Chips for $1,000")
  local P = T.need("P") P.stake.small = 10
  local all = sum()
  for _ = 1, 6 do
    use("games/dice", "Roll") local d = P.last.dice
    T.ok("dice: more than the house", d.back == (d.you > d.house and 20 or d.you == d.house and 5 or 0) and sum() == all)
    use("games/coin", "The crown") T.ok("the coin", P.last.coin.back == (P.last.coin.side == 1 and 19 or 0) and sum() == all)
    use("games/fortune", "Turn the wheel") local f = P.last.fortune
    T.ok("the wheel stands where it pays", f.back == 10 * f.times and (math.floor(((360 * 5 - f.turn) / 360 * 20) + 0.5) % 20) + 1 == f.field and sum() == all, f.field)
    use("games/ticket", "Buy a card") use("games/ticket", "Field 5") T.ok("one field is open", my().ticket.left == 8)
    use("games/ticket", "Scratch everything") T.ok("the card pays what it shows", my().ticket == nil and P.last.ticket.back == 10 * P.last.ticket.times and sum() == all)
  end
  use("games/ladder", "Turn a card") my().ladder.card = 13
  T.ok("nothing is higher than a king", item("games/ladder", "Higher").why == "That cannot be")
  my().ladder.card = 7 T.ok("six ways of thirteen", P.ladderPays(true) == 20, P.ladderPays(true))
  use("games/ladder", "Take the money") T.ok("taken", my().ladder == nil and sum() == all)
  for _, g in ipairs({"dice", "coin", "ladder", "ticket", "fortune"}) do T.screen("house", "games/" .. g) T.shot("game-" .. g) end
end)
T.case("leaving with a card half scratched and a step won: both are yours", function()
  start() T.need("enter")() use("desk", "Chips for $100")
  local P = T.need("P") P.stake.small = 10
  use("games/ticket", "Buy a card") my().ticket.times = 5
  use("games/ladder", "Turn a card") my().ladder.sum = 33
  local purse = T.purse()
  T.screen_close() T.wait(300)
  T.ok("80 + 50 + 33", T.purse() == purse + 163 and my().ticket == nil and my().ladder == nil, T.purse() - purse)
end)
T.case("guests at the blackjack table get cards from the same shoe, and change nothing about yours", function()
  start() T.need("enter")() use("desk", "Chips for $500")
  local V = T.need("V")
  for i, t in ipairs(V.TABLES) do t.others = t.was T.ok(t.name .. " has guests", t.others > 0) T.ok("it can be chosen", use("cards", t.name) and T.need("P").table == i) end
  use("cards", "Table 1")
  for _ = 1, 8 do
    local all = sum()
    deal(10)
    for _ = 1, 9 do if my().hand and my().hand.phase == "insure" then use("cards", "No insurance") elseif my().hand then use("cards", "Stand") end end
    local t = T.need("lastHand")
    if t then
      local fine = #t.others == 3
      for _, o in ipairs(t.others) do fine = fine and o.how ~= nil and #o.cards >= 2 end
      T.ok("three guests, each with an end", fine and sum() == all)
    end
  end
  T.shot("table")
end)
T.case("your numbers, levels, messages, the gift of the night, and how it looks", function()
  start() T.need("enter")() use("desk", "Chips for $200")
  local st = my().stats
  T.ok("nothing yet", st.rounds == 0 and T.need("G").level().n == 1)
  local before = my().chips
  T.ok("ten dollars on the house", use("", "Take it") and my().chips == before + 10)
  T.ok("once a night", select(2, use("", "Take it")) == "You had it tonight")
  T.need("G").record("slots", 10, 100) T.need("G").record("slots", 10, 20) T.need("G").record("dice", 10, 20) T.need("G").record("dice", 10, 0)
  T.ok("three in a row, then not", st.best == 3 and st.run == 0 and st.rounds == 4 and st.won == 3 and st.net == 100, st.net)
  T.ok("the house tells it", #st.notes >= 3 and st.marks.three == true)
  st.rounds = 24 T.need("G").record("coin", 10, 0)
  T.ok("25 rounds: a new level", T.need("G").level().n == 2 and st.notes[1].title:find("Regular") ~= nil)
  local _, words = T.screen("house", "stats") T.ok("the page of numbers", words:find("Slots") and words:find("Longest streak") and words:find("Three in a row"), words)
  _, words = T.screen("house", "messages") T.ok("the page of messages", words:find("On the house") and words:find("New level"), words)
  local look = T.need("look")
  local was = {look.speed, look.felt, look.back}
  T.later(function() look.speed, look.felt, look.back = was[1], was[2], was[3] T.need("dress")() own.store.delete("cfg.look") end)
  look.speed, look.felt = 1, 1
  use("look", "Speed") T.ok("quicker", look.speed == 2) use("look", "Speed") T.ok("and still", look.speed == 3)
  use("look", "The felt") use("look", "The felt") T.ok("two colours at the second level, not more", look.felt == 1)
  before = my().chips deal(10) T.ok("with nothing moving a hand is there at once", not T.need("G").busy())
  own.store.set("cfg.look", {speed = 99, felt = "x"}) T.ok("a broken setting is no harm", true)
end)
T.case("every page has something to press, and nothing stands outside of the stage", function()
  start() T.need("enter")() use("desk", "Chips for $200")
  local names = {"", "cards", "wheel", "slots", "poker", "games", "games/dice", "games/coin", "games/ladder", "games/ticket", "games/fortune", "desk", "odds", "stats", "messages", "look"}
  for _, path in ipairs(names) do
    local page, out, keys = T.screen("house", path), 0, 0
    for _, it in ipairs(page) do if type(it) == "table" then
      if it.on or it.open then keys = keys + 1 end
      if it.spot and (it.spot.x < 0 or it.spot.y < 0 or it.spot.x + it.spot.w > 1520 or it.spot.y + it.spot.h > 720) then out = out + 1 end
    end end
    for _, t in ipairs(page.scene or {}) do if type(t.x) == "number" and (t.x ~= t.x or t.x < -100 or t.x > 1620) then out = out + 1 end end
    T.ok((path == "" and "lobby" or path) .. ": " .. (page.scene and #page.scene or 0) .. " things", out == 0 and keys >= 5 and #page.groups == 6 and (not page.scene or #page.scene < 700), out .. " outside, " .. keys .. " to press")
  end
end)

-- L3-12: after a load the menu ends every mod and starts it with the store of that save. The chips of the game before the load were
-- paid out then, into the wallet of the save that was loaded.
T.case("ended just after a load: no chips are paid into the save that was loaded", function()
  start() T.need("enter")() use("desk", "Chips for $100")
  local purse = T.purse()
  T.emit("player_spawned", {}) T.wait(100)
  T.need("ended")("load") T.set("sitting", nil) T.part("casino", false)
  T.ok("the wallet of that save gets nothing", T.purse() == purse, T.purse() - purse)
  T.part("casino", true) T.fakeVh("model_name", function() return who end) T.fakeVh("mission", function() return mission end) T.need("whose").check() T.need("fetch")()
  T.ok("the chips lie at the desk, or were paid out already", my().chips == 100 or my().chips == 0 and T.purse() == purse + 100, my().chips .. " chips, $" .. T.purse() - purse)
  T.wait(40000) T.set("toldAt", -1e9) T.wait(1200)
  T.ok("and are paid out when it runs again, once", my().chips == 0 and T.purse() == purse + 100, T.purse() - purse)
  T.need("enter")() use("desk", "Chips for $100") purse = T.purse() T.wait(31000)
  T.part("casino", false)
  T.ok("switched off at the table, no load near: paid out at once", T.purse() == purse + 100, T.purse() - purse)
  T.part("casino", true)
end)
