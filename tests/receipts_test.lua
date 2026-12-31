-- receipts.lua outside the game: several mods that sell something, one game with its saves, and what is asked after a load.
--   lua tests/receipts_test.lua <a folder with receipts.lua>
local file = assert(io.open(arg[1] .. "/receipts.lua", "rb"))
local text = file:read("a")
file:close()
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1; if not ok then failed = failed + 1; print("FAIL  " .. what) end end

-- ---------------------------------------------------------------- the game: what a save holds, and what it does not
local game, time, panels, bus, mods, notes
local SCREEN, SWITCH = "DLC::GET_IS_LOADING_SCREEN_ACTIVE", "STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS"
local function fresh() game, time, panels, bus, mods, notes = {clock = 10000.0, body = 1, who = "jason", cash = {jason = 20000, lucia = 9000}, bank = {jason = 100000, lucia = 50000}, screen = false, switch = false, free = true}, 0, {}, {}, {}, {} end
local function save() return {clock = game.clock, who = game.who, cash = {jason = game.cash.jason, lucia = game.cash.lucia}, bank = {jason = game.bank.jason, lucia = game.bank.lucia}} end
local function step()                             -- a second: 30 of the clock's
  time, game.clock = time + 1000, game.clock + 0.5
  if game.booking and time >= game.booking.at then game.bank[game.who] = game.bank[game.who] + game.booking.sum; game.booking = nil end
  local events = bus
  bus = {}
  for _, ev in ipairs(events) do for _, m in pairs(mods) do for _, fn in ipairs(m.on[ev[1]] or {}) do fn(ev[1], ev[2]) end end end
  for _, m in pairs(mods) do
    for i = #m.jobs, 1, -1 do
      local j = m.jobs[i]
      if time >= j.at then
        local ok, ms = coroutine.resume(j.co)
        assert(ok, ms)
        if coroutine.status(j.co) == "dead" then table.remove(m.jobs, i) else j.at = time + (ms or 0) end
      end
    end
    for _, fn in ipairs(m.beats) do fn() end
  end
end
local function run(seconds) for _ = 1, seconds do step() end end

-- ---------------------------------------------------------------- a mod with shelves: buy(), sell(), and KINDS for both
local stores
local function copy(v) if type(v) ~= "table" then return v end local t = {} for k, x in pairs(v) do t[k] = copy(x) end return t end
local function start(id)
  local m = {id = id, on = {}, jobs = {}, beats = {}, stops = {}}
  stores[id] = stores[id] or {things = {}}
  local store = stores[id]
  local vh
  vh = {
    native = function(name)
      if name == SCREEN then return game.screen elseif name == SWITCH then return game.switch end
    end,
    log = function(s) m.log = (m.log or "") .. s .. "\n" end, ticks = function() return time end, has = function(what) return what ~= "save_state" or game.host ~= nil end,
    save_state = function() return game.host ~= "unclear" and game.host or nil end,
    model_key = function() return game.who == "jason" and 0xA1 or 0xB2 end,
    cash = function() return game.cash[game.who] end, bank = function() return game.bank[game.who] end,
    cash_take = function(s) if game.poor or game.cash[game.who] < s then return false, "no" end game.cash[game.who] = game.cash[game.who] - s return true end,
    cash_add = function(s) game.cash[game.who] = game.cash[game.who] + s return true end,
    bank_take = function(s) if game.booking then return false, "busy" end game.booking = {sum = -s, at = time + 3000} return true end,
    bank_add = function(s) if game.booking then return false, "busy" end game.booking = {sum = s, at = time + 3000} return true end,
    store = {get = function(k, d) if store[k] == nil then return d end return copy(store[k]) end, set = function(k, v) m.wrote = (m.wrote or 0) + 1 store[k] = copy(v) end},
    emit = function(name, v) bus[#bus + 1] = {name, copy(v or {})} end,
    on = function(name, fn) m.on[name] = m.on[name] or {}; table.insert(m.on[name], fn) end,
    every = function(_, fn) m.beats[#m.beats + 1] = fn end, on_stop = function(fn) m.stops[#m.stops + 1] = fn end,
    after = function(ms, fn) m.jobs[#m.jobs + 1] = {at = time + ms, co = coroutine.create(fn)} end, wait = function(ms) coroutine.yield(ms) end,
    note = function(v) notes[#notes + 1] = v end, note_close = function(p) if panels[p] then panels[p].open = false end end,
    decide = function(spec) if game.noPanel then return nil end panels[#panels + 1] = {spec = spec, open = true, by = id} return #panels end,
  }
  local S = {me = function() return game.body ~= 0 and game.body or nil end, minute = function() return math.floor(game.clock) end, free = function() return game.free end}
  m.things = store.things
  local function keep() store.things = m.things end
  m.R = assert(load(text, "=receipts"))()(vh, id, S, {
    thing = {has = function(d) return m.things[d.name] == true end, undo = function(d) m.things[d.name] = nil keep() end},
    sold = {undo = function(d) m.things[d.name] = true keep() end},
  })
  function m.buy(name, sum) if sum > 20000 then game.bank[game.who] = game.bank[game.who] - sum else game.cash[game.who] = game.cash[game.who] - sum end m.things[name] = true keep() m.R.bought("thing", sum, name, {name = name}, name) end
  function m.sell(name, sum) game.cash[game.who] = game.cash[game.who] + sum m.things[name] = nil keep() m.R.sold("sold", sum, name, {name = name}, name) end
  mods[id] = m
  return m
end
local function stop(id) for _, fn in ipairs(mods[id].stops) do fn() end mods[id] = nil end
local function world(...) fresh() stores = {} local out = {} for i, id in ipairs({...}) do out[i] = start(id) end run(10) return table.unpack(out) end
local function put(s) game.clock, game.who = s.clock, s.who for k in pairs(s.cash) do game.cash[k], game.bank[k] = s.cash[k], s.bank[k] end game.booking = nil end
local function loaded(s, how)                     -- the game loads this save: a dark screen, then another body
  how = how or {}
  if not how.quiet then game.screen = true end
  run(3)
  put(s)
  if not how.sameBody then game.body = game.body + 1 end
  game.screen = false
  run(how.wait or 14)
end
local function restarted(s, ...)                  -- the game ends and starts again; only the mods named here are on
  local on = {...}
  local was = {} for id in pairs(mods) do was[#was + 1] = id end
  for _, id in ipairs(was) do stop(id) end
  time, bus, panels, game.body = 0, {}, {}, 0
  for _, id in ipairs(#on > 0 and on or was) do start(id) end
  run(5) put(s) game.body = 99 run(14)
end
local function question() for i = #panels, 1, -1 do if panels[i].open then return panels[i], i end end end
local function asked() local c = 0 for _, p in ipairs(panels) do if p.open then c = c + 1 end end return c end
local function answer(id, why) local p = question() p.open = false p.spec.on_answer(id, why) end

-- ---------------------------------------------------------------- the menu keeps the stores itself
local function word(v) game.host = v for _, m in pairs(mods) do for _, fn in ipairs(m.on.save_loaded or {}) do fn("save_loaded", v) end end end
do
  world("cars")
  game.host = {matched = false, asked = false}
  stop("cars")
  local a = start("cars")
  run(10)
  local before = save()
  run(60) a.buy("Emperor", 5000) run(60)
  game.host = "unclear" loaded(before) run(60)
  expect(asked() == 0, "the menu is not sure yet: this waits")
  word({matched = false, asked = false}) run(20)
  expect(asked() == 1, "the menu knew no state of this save: asked here, as before")
  answer("undo") run(5)
  a.buy("Sultan", 4000) run(60)
  game.host = "unclear" loaded(before) word({matched = true, asked = false}) run(60)
  expect(asked() == 0 and a.things.Sultan, "the menu has put the store back: nothing is asked")
  a.buy("Moped", 900) run(60)
  game.host = "unclear" loaded(before) word({matched = false, asked = true}) run(60)
  expect(asked() == 0, "the menu has asked: not a second time")
  game.host = {matched = false, asked = false, on = false}
  a.buy("Boat", 700) run(60)
  loaded(before) run(20)
  expect(asked() == 1, "the next load counts anew, and with the switch of the menu off this one asks")
  word({matched = true, asked = false})
  expect(asked() == 0, "the word of the menu comes late: the question goes")
end

-- ---------------------------------------------------------------- the simple way: buy, load, both answers and none
do
  local a = world("cars")
  local before = save()
  run(60) a.buy("Emperor", 5000) run(60)
  loaded(before)
  local p = question()
  expect(p and p.spec.text:find("Emperor ($5,000)", 1, true), "a car, and a save from before it: asked, with its name and price")
  expect(p and #p.spec.options == 2 and p.spec.options[2].right == "$5,000" and not p.spec.options[2].why, "undo or pay")
  answer("undo") run(5)
  expect(not a.things.Emperor and game.cash.jason == 20000 and #a.R.list == 0, "undone: the car is gone, the money stays")
  loaded(before) expect(asked() == 0, "nothing left to ask")

  a = world("cars") before = save() run(60) a.buy("Emperor", 5000) run(60) loaded(before) answer("pay") run(10)
  expect(a.things.Emperor and game.cash.jason == 15000, "paid: the car stays, the money goes, $" .. game.cash.jason)
  local paid = save() run(60) loaded(paid) expect(asked() == 0, "a save after the payment: nothing to ask")
  loaded(before) expect(asked() == 1, "the old save once more, and the payment is gone again: asked again") answer("undo") run(3) expect(not a.things.Emperor, "undone then")

  a = world("cars") before = save() run(60) a.buy("Emperor", 5000) run(60) loaded(before)
  answer(nil, "closed") run(60) expect(a.things.Emperor and game.cash.jason == 20000 and asked() == 0, "no answer: nothing changes, and it is not asked twice for one load")
  loaded(before) expect(asked() == 1, "asked again after the next load") answer(nil, "closed")
  local near = save() restarted(near) expect(asked() == 1, "and after a restart, though the money is what it was then")
end

-- ---------------------------------------------------------------- what is no load
do
  local a = world("cars")
  run(60) a.buy("Emperor", 5000) run(60) game.clock = game.clock - 400 run(40)
  expect(asked() == 0 and a.things.Emperor and a.log:find("nothing was loaded"), "a clock set back by hand: nothing is asked")
  local after = save() run(20) game.cash.jason = game.cash.jason + 70 run(20) restarted(after) expect(asked() == 0, "a save after that, and a restart: the car is paid in it, nothing is asked")
  a = world("cars") local before = save() run(60) a.buy("Emperor", 5000) run(60) game.clock = game.clock - 60 run(40) loaded(before)
  expect(asked() == 1, "set back by hand, then really an older save: the money came back, so it is asked") answer("undo")
  a = world("cars") a.buy("Emperor", 5000) run(60) game.clock = game.clock - 400 run(30) after = save() run(5) game.cash.jason = game.cash.jason + 900 run(20) loaded(after)
  expect(asked() == 0 and a.things.Emperor, "set back by hand, saved, earned, loaded: only $900 went, nothing is asked")
  a = world("cars") a.buy("Emperor", 5000) run(60) game.clock = game.clock - 400 run(3) game.body = game.body + 1 run(30)
  expect(asked() == 0, "the clock set back, and another body in the same moment: the money did not move, nothing is asked")
  a = world("cars") before = save() run(60) a.buy("Emperor", 5000) run(60) game.body = game.body + 1 game.clock = game.clock + 300 run(30) expect(asked() == 0, "back from the hospital")
  loaded(before) answer(nil, "closed") game.body = game.body + 1 run(30) expect(asked() == 0, "a death after \"Not now\" is no load")
  game.clock = game.clock - 700 run(30) expect(asked() == 0, "nor is the clock")
end

-- ---------------------------------------------------------------- how a load may look
do
  for name, how in pairs({["no loading screen"] = {quiet = true}, ["the same body"] = {sameBody = true}, ["neither: the money and the clock"] = {quiet = true, sameBody = true, wait = 20}}) do
    local a = world("cars") local before = save() run(60) a.buy("Emperor", 5000) run(60) loaded(before, how) expect(asked() == 1, "a load with " .. name)
  end
  local a = world("cars") local before = save() run(60) a.buy("Emperor", 5000) run(60)
  game.cash.jason = 20000 run(2) game.body = game.body + 1 run(2) game.clock = before.clock run(14) expect(asked() == 1, "the money first, then the body, then the clock")
  a = world("cars") run(20) before = save() a.buy("Emperor", 5000) run(30) before.clock = before.clock + 3 loaded(before)
  expect(asked() == 1, "saved in the same minute: the money is what it was just before") answer("undo")
  a = world("cars") a.buy("Emperor", 5000) run(2) before = save() run(30) loaded(before) expect(asked() == 0 and a.things.Emperor, "saved just after it: nothing to ask")
end

-- ---------------------------------------------------------------- one question for all mods
do
  local a, b, c = world("cars", "homes", "pet")
  local before = save()
  run(30) a.buy("Emperor", 5000) run(10) b.buy("Trailer", 30000) run(10) b.buy("Sofa", 900) run(10) c.buy("Cat", 180) run(30)
  loaded(before)
  local p = question()
  expect(asked() == 1 and #panels == 1, "four things of three mods: one question, not " .. #panels)
  expect(p and p.spec.text:find("Trailer ($30,000), Emperor ($5,000), Sofa ($900) and 1 more", 1, true) ~= nil and p.spec.options[2].right == "$36,080", "the dearest first, and the sum")
  expect(p and #p.spec.text <= 260 and #p.spec.note <= 160, "it fits on the panel")
  run(60) expect(#panels == 1, "nobody else asks while it is open")
  answer("undo") run(5) expect(not (a.things.Emperor or b.things.Trailer or b.things.Sofa or c.things.Cat), "all of it undone")
  expect(#notes == 1, "one note")

  a, b, c = world("cars", "homes", "pet") before = save() run(30) a.buy("Emperor", 5000) run(10) b.buy("Trailer", 30000) run(10) c.buy("Cat", 180) run(30) loaded(before) answer("pay") run(30)
  expect(game.cash.jason == 20000 - 5180 and game.bank.jason == 70000, "all of it paid, the large sum by the bank: " .. game.cash.jason .. " " .. game.bank.jason)
  loaded(save()) expect(asked() == 0, "and settled")

  a, b = world("cars", "homes") before = save() run(30) a.buy("Emperor", 5000) run(10) b.buy("Trailer", 30000) run(30) before.bank.jason = 20000 loaded(before)
  expect(question().spec.options[2].why == "Not enough money", "too poor: only undoing it can be chosen") answer(nil, "closed") run(5) expect(a.things.Emperor and b.things.Trailer, "or nothing")
  a, b = world("cars", "homes") before = save() run(30) a.buy("Emperor", 5000) run(10) b.buy("Trailer", 30000) run(30) loaded(before) game.bank.jason = 100 answer("pay") run(60)
  expect(a.things.Emperor and b.things.Trailer and game.cash.jason == 15000 and notes[#notes].text:find("1 of 2"), "the money went in the meantime: what was paid is settled, the rest is said")
  loaded(before) expect(question() ~= nil, "and asked again later")

  a, b = world("cars", "homes") before = save() run(30) a.buy("Emperor", 5000) b.buy("Trailer", 900) run(30) game.free = false loaded(before) run(100) expect(asked() == 0, "not in a mission, a chase or while you are down")
  game.free = true run(10) expect(asked() == 1, "afterwards") answer(nil, "scene") run(5) expect(asked() == 0, "a scene took it away") run(40) expect(asked() == 1, "then it comes once more")
  loaded(before) expect(asked() == 1, "a load while it is open: one question, the new one")
  local one = question() b.on.purchases_open[1]("x", {from = "zoo", who = "A1", list = {{id = 1, sum = 40, what = "Parrot"}}}) a.on.purchases_open[1]("x", {from = "zoo", who = "A1", list = {{id = 1, sum = 40, what = "Parrot"}}})
  run(10) expect(asked() == 1 and question() ~= one and question().spec.text:find("Parrot"), "one that is late: asked anew, with it")
end

-- ---------------------------------------------------------------- the first one does not ask, a mod that was off, a restart in between
do
  local a, b = world("cars", "homes") local before = save() run(30) a.buy("Emperor", 5000) b.buy("Trailer", 900) run(30)
  loaded(before, {wait = 8}) stop("cars") run(60) expect(asked() == 1 and question().by == "homes", "the one whose turn it was is switched off: the next one asks")
  a, b = world("cars", "homes") before = save() run(30) a.buy("Emperor", 5000) b.buy("Trailer", 900) run(60) restarted(before)
  expect(asked() == 1 and question().spec.text:find("Emperor") and question().spec.text:find("Trailer"), "a restart in between: asked after the first load") answer("undo") run(5)
  expect(next(mods.cars.things) == nil and next(mods.homes.things) == nil, "undone")
  a, b = world("cars", "homes") before = save() run(30) a.buy("Emperor", 5000) b.buy("Trailer", 900) run(60) stop("cars") loaded(before)
  expect(asked() == 1 and not question().spec.text:find("Emperor"), "a mod that is off: only the others are asked about") answer("undo") run(5) a = start("cars") run(14)
  expect(asked() == 1 and question().spec.text:find("Emperor"), "switched on again before that hour: asked then") answer("undo") run(5) expect(not a.things.Emperor, "and undone")
  a = world("cars") before = save() run(30) a.buy("Emperor", 5000) run(60) stop("cars") loaded(before) run(400) a = start("cars") run(14) expect(asked() == 0 and a.things.Emperor, "switched on again long after: it can't be told, nothing is taken")
  a = world("cars") run(30) a.buy("Emperor", 5000) run(60) local s = save() restarted(s) expect(asked() == 0, "an ordinary restart")
  s.clock = s.clock - 2 restarted(s) expect(asked() == 0, "and one from a minute before")
end

-- ---------------------------------------------------------------- two characters
do
  local a = world("cars") local before = save() run(30) a.buy("Emperor", 5000) run(30)
  game.switch = true run(3) game.who, game.body, game.switch = "lucia", 50, false run(30) expect(asked() == 0, "a change of the character is no load")
  a.buy("Banshee", 7000) run(30) loaded(before) expect(asked() == 1 and question().spec.text:find("Emperor") and not question().spec.text:find("Banshee"), "Jason is asked about his car") answer("undo") run(5)
  expect(not a.things.Emperor and a.things.Banshee, "and hers stays") game.switch = true run(3) game.who, game.body, game.switch = "lucia", 51, false run(20)
  expect(asked() == 1 and question().spec.text:find("Banshee"), "she is asked when you are her") answer("pay") run(10) expect(game.cash.lucia == 2000 and game.cash.jason == 20000, "and pays from her own money")
end

do
  local a = world("cars") local before = save() run(30) a.buy("Emperor", 5000) run(30) loaded(before) answer(nil, "closed") run(5)
  game.switch = true run(3) game.who, game.body, game.switch = "lucia", 50, false run(30) game.switch = true run(3) game.who, game.body, game.switch = "jason", 51, false run(30)
  expect(asked() == 0 and a.things.Emperor, "\"Not now\", then a change to her and back: not asked twice for one load")
  a = world("cars") before = save() run(30) a.buy("Tower", 30000) run(30) before.bank.jason, before.cash.jason = 30000, 0 loaded(before) expect(question().spec.options[2].why == "Not enough money", "the last dollar stays in the account") answer(nil, "closed")
end

-- ---------------------------------------------------------------- sold instead of bought
do
  local a = world("cars") a.buy("Emperor", 5000) run(30) local before = save() run(30) a.sell("Emperor", 6000) run(30) loaded(before)
  expect(asked() == 1 and question().spec.text:find("You sold this") and question().spec.options[2].right == "$6,000", "sold after the save: the money is gone") answer("undo") run(5) expect(a.things.Emperor, "undone: it is yours again")
  a = world("cars") a.buy("Emperor", 5000) run(30) before = save() run(30) a.sell("Emperor", 6000) run(30) loaded(before) answer("pay") run(15) expect(not a.things.Emperor and game.cash.jason == 15000 and game.bank.jason == 106000, "or you get the money")
  a = world("cars") before = save() run(30) a.buy("Emperor", 5000) run(30) a.sell("Emperor", 6000) run(30) loaded(before) expect(asked() == 0 and #a.R.list == 0, "bought and sold after the save: nothing to settle")
  a = world("cars") before = save() run(30) a.buy("Emperor", 5000) run(30) a.things.Emperor = nil loaded(before) expect(asked() == 0, "used up or lost in the meantime: nothing to settle")
end

-- ---------------------------------------------------------------- a damaged book, and one from a mod that sells other things now
do
  fresh() stores = {cars = {things = {}, receipts = {list = {{kind = "thing"}, 7, {kind = "gone", t = 5, sum = 3, who = "A1"}, {kind = "thing", t = 99999, sum = 10, who = "A1", what = "Ball", data = {name = "Ball"}}}, money = 4}}}
  local a = start("cars") run(14) expect(#a.R.list == 1 or #a.R.list == 0, "only what can be read") for i = 1, 80 do a.buy("x" .. i, 1) end expect(#a.R.list == 60, "sixty entries at the most, not " .. #a.R.list)
end
do                                               -- nothing happens: the clock alone is no reason to write every half a minute
  fresh() stores = {} local a = start("cars") run(20) a.buy("Quiet", 100) run(120) a.wrote = 0 run(1200)
  expect(a.wrote >= 3 and a.wrote <= 5, "twenty quiet minutes: written every five, " .. a.wrote)
  a.buy("Loud", 100) a.wrote = 0 run(60) expect(a.wrote >= 1, "your money moved: written soon")
end
print(string.format("receipts_test: %s, %d checks", failed == 0 and "PASS" or failed .. " FAILED", checks))
os.exit(failed == 0 and 0 or 1)
