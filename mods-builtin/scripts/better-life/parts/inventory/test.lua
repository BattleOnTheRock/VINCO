-- Test of Inventory (docs/mod-tests.md): the rules of the places alone, with a bag that is slow, refuses or never answers; then the part itself
-- with a made-up bag, its window, and what Needs and Injuries do with what is used there. Nothing here touches your own things.
local BAR, SODA, GAUZE, STORY, CARD = 0x11110001, 0x11110002, 0xA059B91C, 0x11110004, 0x11110005
local PISTOL, RIFLE, KNIFE = 0x22220001, 0x22220002, 0x22220003
local GOODS = {
  [BAR] = {name = "Bar", group = "food"}, [SODA] = {name = "Soda", group = "food"}, [GAUZE] = {name = "Gauze", group = "health"}, [STORY] = {name = "Letter", group = "story"},
  [CARD] = {name = "Card 7", group = "cards"}, [PISTOL] = {name = "Pistol", weapon = {word = "pistol_test", size = 17, rounds = 60, magazine = 17, hand = false}},
  [RIFLE] = {name = "Rifle", weapon = {word = "autorifle_test", size = 30, rounds = 90, hand = false}}, [KNIFE] = {name = "Knife", weapon = {word = "melee_knife_test", hand = false}},
}

-- ---------------------------------------------------------------------------------------------------- the rules alone
local function rules(counts)                       -- items.lua with a world of its own
  local w = {t = 1000, min = 500, bag = counts or {}, store = {}, told = {}, at = {x = 0, y = 0, z = 0}, delay = 0, due = {}}
  local host = {
    get = function(k) return w.store[k] end, set = function(k, v) w.store[k] = v end, now = function() return w.t end, minute = function() return w.min end,
    here = function() return w.at end, tell = function(e, v) w.told[#w.told + 1] = {e, v} end,
    count = function(h) if w.blind then return nil end return w.bag[h] or 0 end,
  }
  local function later(h, n)
    if w.refuse then return nil, "no" end
    if not w.never then w.due[#w.due + 1] = {at = w.t + w.delay, h = h, n = n} end
    return true
  end
  host.take, host.give = function(h, n) return later(h, -n) end, function(h, n) return later(h, n) end
  function w.new()                                 -- as after a start: only what was kept
    w.I = load(vh.read_file("parts/inventory/items.lua"), "=items-test")()(host)
    local I = w.I
    I.define("g:bar", {source = "game", hash = BAR, name = "Bar", tab = "food", size = I.SMALL, stack = 5})
    I.define("g:meat", {source = "game", hash = SODA, name = "Meat", tab = "loot", size = I.MEDIUM, stack = 3})
    I.define("g:letter", {source = "game", hash = STORY, name = "Letter", tab = "loot", size = I.SMALL, story = true})
    I.define("w:pistol", {source = "game", hash = PISTOL, name = "Pistol", tab = "guns", size = I.SMALL, fits = "side"})
    I.define("w:rifle", {source = "game", hash = RIFLE, name = "Rifle", tab = "guns", size = I.LONG, fits = "long"})
    I.define("shirt", {name = "Shirt", tab = "clothes", size = I.MEDIUM, stack = 1})
    I.define("torch", {name = "Torch", tab = "tools", size = I.SMALL, stack = 4})
    I.load()
    return I
  end
  function w.sync() w.I.sync("game", {["g:bar"] = w.bag[BAR], ["g:meat"] = w.bag[SODA], ["g:letter"] = w.bag[STORY], ["w:pistol"] = w.bag[PISTOL], ["w:rifle"] = w.bag[RIFLE]}) end
  function w.pass(ms)
    for _ = 1, ms, 250 do
      w.t = w.t + 250
      for i = #w.due, 1, -1 do local d = w.due[i] if w.t >= d.at then w.bag[d.h] = (w.bag[d.h] or 0) + d.n table.remove(w.due, i) end end
      w.I.poll()
    end
  end
  function w.lies(kind) local n = 0 for _, g in ipairs(w.I.lies()) do if g.kind == kind then n = n + g.n end end return n end
  function w.wrong()                               -- nil, or what breaks a rule
    local taken, ids = {}, {}
    for _, e in ipairs(w.I.list()) do
      local k, place, i = w.I.kinds[e.kind], e.at:match("^(%l+):(%d+)$")
      i = tonumber(i)
      if ids[e.id] then return "twice the same id " .. e.id end
      ids[e.id] = true
      for j = i, i + (k.room or 1) - 1 do
        if taken[place .. ":" .. j] then return "two at " .. place .. ":" .. j end
        taken[place .. ":" .. j] = true
      end
      if e.n < 1 or e.n > k.stack then return e.kind .. " x" .. e.n end
      if place ~= "pack" and i > w.I.PLACES[place].slots then return "outside: " .. e.at end
      if w.I.fits(e.kind, place, i, w.I.entry(e.id)) and not (place == "pack" and i > w.I.PLACES.pack.slots) then return e.kind .. " at " .. e.at end
    end
  end
  function w.first(kind) for _, e in ipairs(w.I.list()) do if e.kind == kind then return e end end end
  w.new()
  w.sync()
  return w
end

T.case("rules: twenty thousand moves lose nothing and double nothing", function()
  local w = rules({[BAR] = 23, [SODA] = 7, [PISTOL] = 1, [RIFLE] = 2, [STORY] = 1})
  w.I.add("shirt", 3, {soft = true}) w.I.add("torch", 9, {soft = true})
  local want = {["g:bar"] = 23, ["g:meat"] = 7, ["w:pistol"] = 1, ["w:rifle"] = 2, ["g:letter"] = 1, shirt = 3, torch = 9}
  local seed, wrong, done, no = 7, nil, 0, 0
  local function dice(n) seed = (seed * 1103515245 + 12345) % 2147483648 return seed // 65536 % n + 1 end
  local places = {"pockets", "pack", "quick"}
  for i = 1, 20000 do
    local list = w.I.list()
    local e = list[dice(#list)]
    local ok = w.I.move(e.id, places[dice(3)] .. ":" .. dice(14), dice(3) == 1 and dice(e.n) or nil)
    if ok then done = done + 1 else no = no + 1 end
    if dice(400) == 1 then w.I.sort() end
    if i % 20 == 0 then
      wrong = w.wrong()
      for kind, n in pairs(want) do if w.I.count(kind) ~= n then wrong = kind .. ": " .. w.I.count(kind) .. " of " .. n end end
      if wrong then wrong = "after " .. i .. ": " .. wrong break end
    end
    if i % 250 == 0 then T.wait(20) end
  end
  T.ok("nothing is lost, doubled or where it does not fit", not wrong, wrong or done .. " done, " .. no .. " refused")
  T.ok("both kinds of answer came", done > 1000 and no > 1000, done .. ", " .. no)
end)

T.case("rules: where things go", function()
  local w = rules({[PISTOL] = 1, [RIFLE] = 3, [BAR] = 12})
  local I = w.I
  T.ok("a pistol goes to the first quick place", w.first("w:pistol").at == "quick:1", w.first("w:pistol").at)
  local at = {} for _, e in ipairs(I.list{kind = "w:rifle"}) do at[e.at] = true end
  T.ok("two rifles to theirs, the third on top of the backpack: what the game gives always arrives", at["quick:2"] and at["quick:3"] and at["pack:13"])
  T.ok("twelve bars are three piles", #I.list{kind = "g:bar"} == 3)
  local bar = w.first("g:bar")
  T.ok("a rifle not into a pocket", select(2, I.move(w.first("w:rifle").id, "pockets:9")) == "size")
  T.ok("no place of that name", select(2, I.move(bar.id, "boot:1")) == "place" and select(2, I.move(bar.id, "pockets:13")) == "full")
  T.ok("one that is gone", select(2, I.move("a999", "pockets:1")) == "gone")
  I.move(bar.id, "quick:5") w.bag[BAR] = 13 w.sync()
  T.ok("one more finds its pile", #I.list{kind = "g:bar"} == 3 and I.count("g:bar") == 13)
  w.bag[BAR] = 0 w.sync() w.bag[BAR] = 2 w.sync()
  T.ok("eaten up and bought again: to its old place", w.first("g:bar").at:match("^%l+") ~= "pack", w.first("g:bar").at)
  local a = I.add("shirt", 1, {cond = 90}) I.add("shirt", 1, {cond = 40})
  T.ok("clothes with a condition are one a place, in the backpack", a and #I.list{kind = "shirt"} == 2 and I.entry(a).at:match("^pack") and I.entry(a).cond == 90)
  I.add("torch", 1, {cond = 90}) I.add("torch", 1, {cond = 84}) I.add("torch", 1, {cond = 20})
  local t = I.list{kind = "torch"}
  T.ok("piles only of what is alike, and as good as the worst", #t == 2 and (t[1].cond == 84 or t[2].cond == 84), #t)
  local h = I.hold(a, 1)
  T.ok("held back for a deal: nobody takes it", h and select(2, I.drop(a)) == "busy" and I.count("shirt") == 2)
  I.release(h)
  T.ok("and free again", I.drop(a) == true and w.lies("shirt") == 1)
end)

T.case("rules: clothes to change into", function()
  local w = rules({})
  local I = w.I
  local one = {pack = 1, pockets = 0, quick = 0}
  for _, id in ipairs({"outfit:a", "outfit:b"}) do I.define(id, {name = id, tab = "clothes", group = "outfit", size = I.MEDIUM, room = 2, most = one}) end
  I.define("cap", {name = "Cap", tab = "clothes", group = "clothes", size = I.SMALL}) I.define("jacket", {name = "Jacket", tab = "clothes", group = "clothes", size = I.MEDIUM})
  local a = I.add("outfit:a", 1)
  T.ok("a whole change goes into the backpack and takes two places", a and I.entry(a).at == "pack:1" and I.at("pack", 2) == I.entry(a))
  T.ok("a second one stays out", select(2, I.add("outfit:b", 1)) == "full" and I.count("outfit:b") == 0)
  T.ok("it can be moved along, over its own places too", I.move(a, "pack:2") and I.move(a, "pack:5") and I.at("pack", 6) == I.entry(a))
  T.ok("not over the edge, nor into a pocket", select(2, I.move(a, "pack:12")) == "full" and select(2, I.move(a, "pockets:1")) == "size")
  local c, j = I.add("cap", 1), I.add("jacket", 1)
  T.ok("a cap into a pocket, a jacket into the backpack", I.entry(c).at == "pockets:1" and I.entry(j).at == "pack:1" and select(2, I.move(j, "pockets:2")) == "size")
  I.sort()
  T.ok("sorted: all is there, and nothing lies on the other", I.count("outfit:a") == 1 and I.count("jacket") == 1 and not w.wrong())
end)

T.case("rules: a full bag refuses only what you put in yourself", function()
  local w = rules({})
  for _ = 1, 12 do w.I.add("shirt", 1) end
  local ok, why = w.I.add("shirt", 1)
  T.ok("a mod hears that it is full", not ok and why == "full", tostring(why))
  T.ok("a soft one arrives all the same", w.I.add("shirt", 1, {soft = true}) and w.I.count("shirt") == 13)
  T.ok("nobody moves one more on top", select(2, w.I.move(w.first("shirt").id, "pack:14")) == "full")
end)

T.case("rules: out of the bag, however the game answers", function()
  local w = rules({[BAR] = 4})
  local I, got = w.I, nil
  local function drop(n) got = nil return I.drop(w.first("g:bar").id, n, function(ok, k) got = {ok, k} end) end
  w.refuse = true
  local ok, why = drop(2)
  T.ok("the game refuses: all as before", not ok and why == "game" and I.count("g:bar") == 4 and w.lies("g:bar") == 0 and not I.moving and not w.store.inv_log)
  w.refuse, w.delay = nil, 1000
  T.ok("it says yes and takes a second", drop(2) == true)
  T.ok("until then it is grey, and nothing lies there", I.moving and w.lies("g:bar") == 0 and I.count("g:bar") == 4)
  T.ok("nothing else is booked meanwhile", select(2, drop(1)) == "busy" and select(2, I.move(w.first("g:bar").id, "pockets:9")) == "busy")
  w.pass(1500)
  T.ok("then it lies there", got and got[1] and got[2] == 2 and w.lies("g:bar") == 2 and I.count("g:bar") == 2 and not w.store.inv_log)
  w.delay = 19000 drop(1) w.pass(18000)
  T.ok("nineteen seconds: still under way", I.moving ~= nil)
  w.pass(2000)
  T.ok("and there at last", w.lies("g:bar") == 3 and I.count("g:bar") == 1)
  w.never = true drop(1) w.pass(21000)
  local late for _, x in ipairs(w.told) do late = late or x[1] == "late" end
  T.ok("no answer: it is said", late and I.moving ~= nil)
  w.pass(100000)
  T.ok("and after two minutes the count is what counts", not I.moving and got and not got[1] and I.count("g:bar") == 1 and w.lies("g:bar") == 3 and w.bag[BAR] == 1)
  w.never, w.delay = nil, 0
  got = nil I.pick(I.lies()[1].id, nil, 3, function(o, k) got = {o, k} end) w.pass(500)
  T.ok("picked up: all four are in the bag again", got and got[1] and w.bag[BAR] == 4 and I.count("g:bar") == 4 and w.lies("g:bar") == 0)
end)

T.case("rules: the game ends in the middle, at every step", function()
  for _, way in ipairs({"drop", "pick"}) do
    for _, answered in ipairs({false, true}) do
      local w = rules({[BAR] = 4})
      if way == "pick" then w.I.drop(w.first("g:bar").id, 4) w.pass(500) end
      w.delay = 1000
      if way == "drop" then w.I.drop(w.first("g:bar").id, 3) else w.I.pick(w.I.lies()[1].id, nil, 3) end
      if answered then for _, d in ipairs(w.due) do w.bag[d.h] = w.bag[d.h] + d.n end end      -- the game did it, and nobody saw it
      w.due = {}
      w.blind = true
      w.new()
      local wait = w.I.resume()
      w.blind = false
      T.ok(way .. ", " .. (answered and "done" or "not done") .. ": it waits until the bag can be read", wait == false and w.store.inv_log ~= nil)
      w.I.resume() w.sync()
      local all = w.bag[BAR] + w.lies("g:bar")
      T.ok(way .. ", " .. (answered and "done" or "not done") .. ": all four are there, once", all == 4 and w.I.count("g:bar") == w.bag[BAR] and not w.store.inv_log, w.bag[BAR] .. " in the bag, " .. w.lies("g:bar") .. " on the ground")
    end
  end
end)

T.case("rules: the ground", function()
  local w = rules({[BAR] = 4, [STORY] = 1})
  T.ok("nothing of a story is put down", select(2, w.I.drop(w.first("g:letter").id)) == "locked")
  w.I.drop(w.first("g:bar").id, 1) w.pass(500)
  w.at = {x = 10, y = 0, z = 0}
  T.ok("ten metres on it is out of reach", #w.I.near(w.at) == 0)
  w.min = w.min + 1439 w.I.pass()
  T.ok("a day of the game it stays", w.lies("g:bar") == 1)
  w.min = w.min + 2 w.I.pass()
  T.ok("then it is gone", w.lies("g:bar") == 0)
  for i = 1, 12 do w.at = {x = i * 20, y = 0, z = 0} if i <= 10 then w.I.add("torch", 1) w.I.drop(w.first("torch").id, 1) end end
  w.I.add("torch", 1)
  T.ok("ten places at most", select(2, w.I.drop(w.first("torch").id, 1)) == "full" and w.lies("torch") == 10)
  w.min = 100 w.I.pass() w.min = 100 + 1441 w.I.pass()
  T.ok("an older save with an earlier clock: a day from then", w.lies("torch") == 0)
end)

T.case("rules: a file with nonsense in it", function()
  local w = rules({[BAR] = 2})
  w.store.inv = {next = "x", list = {5, {id = "a1"}, {id = "a2", kind = "g:bar", n = -3, at = "pockets:1"}, {id = "a3", kind = "g:bar", n = 2, at = "nowhere:1"}, {id = "a4", kind = "torch", n = 2, at = "pockets:3"}, {id = "a4", kind = "torch", n = 2, at = "pockets:4"}}, seat = 7}
  w.store.inv_ground, w.store.inv_log = {{kind = "x"}, "y"}, {way = "out", hash = "z"}
  w.new() w.I.resume() w.sync()
  T.ok("what makes sense stays, the rest is left out, and the count is right", w.I.count("torch") == 2 and w.I.count("g:bar") == 2 and #w.I.lies() == 0 and not w.store.inv_log and not w.wrong(), w.wrong())
end)

-- ---------------------------------------------------------------------------------------------------- the part itself
local I, act, read = T.need("I"), T.need("act"), T.need("look")
local STARTED = 3000
local function sent(event) local n, v = T.sent(event) return (tonumber(n) or 0) > 0 and (v or true) or nil end
local function world(bag)                          -- a made-up bag in place of the player's
  local w = {bag = bag, delay = 0, hand = nil, mission = false, why = nil}
  T.fakeVh("carried", function()
    if w.why then return nil, w.why end
    local list = {}
    for hash, n in pairs(w.bag) do
      if n > 0 then
        local g = GOODS[hash]
        local gun
        if g.weapon then gun = {} for k, v in pairs(g.weapon) do gun[k] = v end gun.hand = w.hand == hash end
        list[#list + 1] = {hash = hash, name = g.name, group = g.group, n = n, weapon = gun}
      end
    end
    table.sort(list, function(a, b) return a.hash < b.hash end)
    return list
  end)
  local function change(by) return function(hash, n) if w.refuse then return false, "no" end w.asked = (w.asked or 0) + 1 vh.after(w.delay, function() w.bag[hash] = (w.bag[hash] or 0) + by * n end) return true, "ok" end end
  T.fakeVh("take_item", change(-1)) T.fakeVh("give_item", change(1))
  T.fakeVh("mission", function() return w.mission end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 0)
  T.fake("WEAPON::SET_CURRENT_PED_WEAPON", function(_, hash) w.hand = hash end)
  local kept = {}
  for _, key in ipairs({"inv", "inv_log", "inv_jason", "inv_lucia", "inv_log_jason", "inv_log_lucia", "inv_ground"}) do kept[key] = false end
  local V = T.need("_ENV").vh.store
  for key in pairs(kept) do kept[key] = V.get(key) V.set(key, nil) end
  T.later(function() I.leave() for key in pairs(kept) do V.set(key, kept[key]) end I.load() end)
  if not T.get("ready") then T.till(STARTED, function() return T.get("ready") end) end
  I.leave() I.load() read()
  function w.first(kind) for _, e in ipairs(I.list()) do if e.kind == kind then return e end end end
  return w
end
local function isUp() return tostring(T.screen()):match("bag$") ~= nil end      -- as a part it is called "inventory.bag"
local function k(hash, gun) return string.format(gun and "w:0x%08X" or "g:0x%08X", hash) end
local function thing(p, name) for _, t in ipairs(p.things) do if t.name == name then return t end end end
local function row(p, name) for _, r in ipairs(p.rows) do if r.name == name then return r end end end

T.case("window: what you carry, in places", function()
  local w = world({[BAR] = 4, [GAUZE] = 2, [PISTOL] = 1, [RIFLE] = 1, [KNIFE] = 1, [STORY] = 1, [CARD] = 3})
  T.press("Open the inventory") T.wait(400)
  T.ok("it opens", isUp(), tostring(T.screen()))
  local p = T.screen("bag")
  T.ok("goods and guns, each once", thing(p, "Bar").n == 4 and thing(p, "Pistol").place == "quick:1" and thing(p, "Rifle").place == "quick:2" and thing(p, "Knife").place == "quick:4" and #p.things == 6, #p.things)
  T.ok("collected things are papers, not in the pockets", not thing(p, "Card 7") and row(p, "Card 7") and row(p, "Card 7").right == "x3" and row(p, "Card 7").tab == "papers")
  T.ok("a thing of the story is marked", thing(p, "Letter").story == true)
  T.ok("no boot, and nothing lies here: three places", #p.places == 3)
  T.shot("inventory")
  T.press("Open the inventory") T.wait(200)
  T.ok("the same again closes it", T.screen() == nil)
  T.ok("nothing was given or taken", not w.asked)
end)

T.case("window: each thing in its section, with its own symbol", function()
  local ROD, FUEL, BEER, SMOKE = 0x0A0B0C01, 0x0A0B0C02, 0x9A004546, 0x3C9C3511
  GOODS[ROD] = {name = "Fishing rod", weapon = {word = "sports_fishingrod", hand = false}}
  GOODS[FUEL] = {name = "Jerry can", weapon = {word = "tool_fuelcan", hand = false}}
  GOODS[BEER], GOODS[SMOKE] = {name = "Beer", group = "food"}, {name = "Cigarettes", group = "health"}
  world({[ROD] = 1, [FUEL] = 1, [BEER] = 2, [SMOKE] = 60, [KNIFE] = 1, [PISTOL] = 1})
  local p = T.screen("bag")
  local function is(name, tab, group, icon)
    local t = thing(p, name)
    T.ok(name .. ": " .. tab .. ", " .. group, t and t.tab == tab and t.group == group and (not icon or t.icon == icon), t and ("%s %s %s"):format(t.tab, t.group, t.icon) or "not there")
  end
  is("Fishing rod", "tools", "Sport and leisure") is("Jerry can", "tools", "Tools", "can")
  is("Knife", "guns", "Melee") is("Pistol", "guns", "Handguns")
  is("Beer", "food", "Drinks", "beer") is("Cigarettes", "health", "To smoke", "cigarettes")
  T.ok("sixty cigarettes lie on one pile", thing(p, "Cigarettes") and thing(p, "Cigarettes").n == 60)
  for _, h in ipairs{ROD, FUEL, BEER, SMOKE} do GOODS[h] = nil end
end)

T.case("window: eating and medicine only while somebody knows what they do", function()
  local w = world({[BAR] = 4, [GAUZE] = 2})
  T.emit("stock", {from = "needs", list = {}, uses = {}}) T.emit("stock", {from = "injuries", list = {}, uses = {}}) T.wait(100)
  local p = T.screen("bag")
  T.ok("without Needs: no button, but a line about it", not thing(p, "Bar").main and thing(p, "Bar").note:find("Needs", 1, true))
  T.ok("and pressing it changes nothing", act("main", {id = w.first(k(BAR)).id}) == false and not w.asked)
  T.emit("stock", {from = "needs", list = {}, uses = {{hash = BAR, word = "Eat", icon = "bar"}}}) T.wait(100)
  p = T.screen("bag")
  T.ok("with it: Eat", thing(p, "Bar").main == "Eat" and not thing(p, "Bar").note)
  T.mark()
  act("main", {id = w.first(k(BAR)).id}) T.wait(700)
  local used = sent("item_used")
  T.ok("one is out of the bag, and it is told", w.bag[BAR] == 3 and I.count(k(BAR)) == 3 and used and used.hash == BAR, w.bag[BAR])
  w.refuse = true T.mark()
  act("main", {id = w.first(k(BAR)).id}) T.wait(500)
  T.ok("the game refuses: nothing was eaten", w.bag[BAR] == 3 and I.count(k(BAR)) == 3 and not sent("item_used"))
end)

T.case("window: guns are taken in the hand and never booked", function()
  local w = world({[PISTOL] = 1, [BAR] = 1})
  local id = w.first(k(PISTOL, true)).id
  T.ok("Take in hand", thing(T.screen("bag"), "Pistol").main == "Take in hand")
  act("main", {id = id}) T.wait(900)
  T.ok("the game was asked, and it says so", w.hand == PISTOL and thing(T.screen("bag"), "Pistol").main == "Put it away")
  act("main", {id = id}) T.wait(900)
  T.ok("away again", w.hand ~= PISTOL)
  T.ok("it cannot be put down", act("drop", {id = id}) == false and thing(T.screen("bag"), "Pistol").keep ~= nil and not w.asked)
end)

T.case("window: put down, and picked up again", function()
  local w = world({[BAR] = 14})
  T.fake("ENTITY::GET_ENTITY_COORDS", {x = 100, y = 200, z = 30})
  local id = w.first(k(BAR)).id
  T.toggle("Things can be put down", false)
  T.ok("switched off: no", act("drop", {id = id, n = 1}) == false and not w.asked)
  T.toggle("Things can be put down", true)
  T.mark()
  T.ok("it may", act("drop", {id = id, n = 5}) ~= false) T.wait(700)
  local p = T.screen("bag")
  T.ok("it lies here, in a place of its own", w.bag[BAR] == 9 and #p.places == 4 and p.places[4].id == "ground" and p.places[4].other and I.count(k(BAR)) == 9, w.bag[BAR])
  T.ok("nobody takes it for a meal", not sent("item_used"))
  local g = I.lies()[1]
  T.ok("dragged back", act("move", {id = g.id, to = "pockets:9"}) ~= false) T.wait(700)
  T.ok("all of it is there", w.bag[BAR] == 14 and #I.lies() == 0 and #T.screen("bag").places == 3, w.bag[BAR])
  T.fake("PED::GET_VEHICLE_PED_IS_USING", 77)
  T.ok("not out of a car", act("drop", {id = w.first(k(BAR)).id, n = 1}) == false)
end)

T.case("window: a mission, a bag that cannot be read, and closing", function()
  local w = world({[BAR] = 4})
  local id = w.first(k(BAR)).id
  w.mission = true
  T.ok("in a mission nothing moves", act("move", {id = id, to = "pockets:5"}) == false and act("sort", {}) == false and T.screen("bag").locked:find("mission", 1, true))
  w.mission, w.why = false, "reading"
  read()
  T.ok("the list is not read yet: it says so, and nothing is thrown away", T.screen("bag").locked ~= nil and I.count(k(BAR)) == 4)
  w.why = nil read()
  T.ok("then it goes on", not T.screen("bag").locked)
  for _, why in ipairs({"mission", "danger", "scene", "off", "closed"}) do
    T.press("Open the inventory") T.wait(300)
    local up = isUp()
    T.screen_close(why) T.wait(100)
    T.ok("closed by the game: " .. why, up and T.screen() == nil and T.get("open") == false)
  end
end)

T.case("window: keys and papers", function()
  world({[BAR] = 1})
  T.emit("my_cars", {from = "test", list = {{id = "c1", name = "Banshee", state = "parked", area = "Ocean Beach", x = 1, y = 2, z = 3}, {id = "c2", name = "Stanier", state = "wreck", x = 1, y = 2, z = 3}, 5, {id = "c3"}}})
  T.emit("places", {from = "Homes", list = {{name = "Flat on Ocean Drive", x = 1, y = 2, z = 3}, {name = "For sale: Villa", x = 1, y = 2, z = 3}}})
  T.emit("docs", {from = "driving", list = {{id = "licence", group = "Papers", name = "Driving licence", sub = "in order", tone = "good", items = {{text = "Points", right = "2"}}}}}) T.wait(100)
  local p = T.screen("bag")
  T.ok("a key for each car and each home of yours", row(p, "Banshee") and row(p, "Banshee").sub == "parked, Ocean Beach" and row(p, "Stanier").tone == "warn" and row(p, "Flat on Ocean Drive").tab == "keys" and not row(p, "For sale: Villa"))
  T.ok("papers with what stands on them", row(p, "Driving licence") and row(p, "Driving licence").facts[1].value == "2")
  T.mark()
  act("row", {id = row(p, "Banshee").id, act = "lead", tab = "keys"}) T.wait(100)
  local to = sent("guide_to")
  T.ok("Lead me there", to and to.name == "Banshee" and to.x == 1)
  T.ok("a row that is gone", act("row", {id = "car:none", act = "lead"}) == false)
end)

T.case("window: things of other parts are only shown", function()
  local w = world({[BAR] = 1})
  T.emit("stock", {from = "backroom", list = {{id = "loot1", name = "Radio", n = 1, hot = true, tab = "loot"}, {id = 5}, "x"}}) T.wait(100)
  local t = thing(T.screen("bag"), "Radio")
  T.ok("it stands there, as stolen", t and t.hot == true and t.keep ~= nil)
  T.ok("and cannot be put down", act("drop", {id = t.id, n = 1}) == false and not w.asked)
  T.emit("stock", {from = "backroom", list = {}}) T.wait(100)
  T.ok("sold there: gone here", not thing(T.screen("bag"), "Radio"))
end)

T.case("with Needs: what you eat here fills you once, what you put down does not", function()
  if not T.part then return T.skip("only as a part of Better Life") end
  local WATER = 0x69BC5388
  GOODS[WATER] = {name = "Water", group = "food"}
  local w = world({[WATER] = 5})
  T.fake("ENTITY::GET_ENTITY_COORDS", {x = 100, y = 200, z = 30})
  T.part("needs") T.wait(1500)
  T.emit("stock_ask", {}) T.wait(200)
  local t = thing(T.screen("bag"), "Water")
  T.ok("Needs knows it: Drink", t and t.main == "Drink", t and tostring(t.main))
  T.mark()
  act("main", {id = t.id}) T.wait(700)
  T.ok("one less, and it is told once", w.bag[WATER] == 4 and sent("item_used") ~= nil)
  T.mark()
  act("drop", {id = w.first(k(WATER)).id, n = 1}) T.wait(700)
  T.ok("put down: not used", w.bag[WATER] == 3 and sent("item_used") == nil and sent("item_leaves") ~= nil)
end)

T.case("window: pictures of its sides", function()
  local w = world({[BAR] = 9, [SODA] = 3, [GAUZE] = 2, [PISTOL] = 1, [RIFLE] = 1, [KNIFE] = 1, [STORY] = 1, [CARD] = 3})
  T.fake("ENTITY::GET_ENTITY_COORDS", {x = 100, y = 200, z = 30})
  T.screen("bag") T.shot("bag")
  act("drop", {id = w.first(k(SODA)).id, n = 1}) T.wait(700)
  local p = T.screen("bag") T.shot("bag-ground")
  T.look("The window over the game: is it sharp, does it stand on the right, does the game behind it keep its brightness?")
  T.ok("with something on the ground there are two sides", #p.places == 4)
end)

T.case("in the game: what you really carry", function()       -- only read: nothing is moved, given or taken
  local all, why
  T.till(20000, function() all, why = vh.carried() return all ~= nil or why ~= "reading" end)
  T.game("the game's own list can be read", all ~= nil and #all > 0, all and #all .. " kinds" or tostring(why))
  if not all then return end
  local kinds, odd, hands = {}, 0, 0
  for _, c in ipairs(all) do
    local what = c.weapon and "guns" or c.group or "none"
    kinds[what] = (kinds[what] or 0) + 1
    if c.n < 1 or c.name == "" or c.name:find("_", 1, true) then odd = odd + 1 end
    if c.weapon and c.weapon.hand then hands = hands + 1 end
    T.value("carried " .. c.name, c.n)
  end
  local words = {}
  for what, n in pairs(kinds) do words[#words + 1] = what .. " " .. n end
  table.sort(words)
  T.game("each has a name and a number", odd == 0, odd .. " odd ones; " .. table.concat(words, ", "))
  T.game("at most one gun is in the hand", hands <= 1, hands)
  local again = vh.carried()
  T.game("asked twice, the same answer", again and #again == #all, again and #again)
end)

T.case("in the game: the window stands there for ten seconds", function()
  world({[BAR] = 4, [SODA] = 3, [GAUZE] = 2, [PISTOL] = 1, [RIFLE] = 1})
  local ped, V = T.need("_ENV").vh.native("PLAYER::PLAYER_PED_ID"), T.need("_ENV").vh
  local from = V.native("ENTITY::GET_ENTITY_COORDS", ped, true)
  local health = V.native("ENTITY::GET_ENTITY_HEALTH", ped)
  T.press("Open the inventory") T.wait(600)
  local up = isUp()
  T.ok("it opens", up)
  T.shot("inventory-open")
  T.wait(10000)
  T.ok("it stays open and closes by itself only for a reason", isUp(), tostring(T.screen()))
  if isUp() then T.press("Open the inventory") end
  T.wait(400)
  local to = V.native("ENTITY::GET_ENTITY_COORDS", ped, true)
  T.game("you stand where you stood, unhurt", from and to and math.abs(from.x - to.x) + math.abs(from.y - to.y) < 0.5 and V.native("ENTITY::GET_ENTITY_HEALTH", ped) == health)
  T.shot("inventory-closed")
  T.look("Before and after: the same picture of the game, the camera did not turn, and the keys work again")
end)
