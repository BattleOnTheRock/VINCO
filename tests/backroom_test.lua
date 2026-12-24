-- Backroom outside the game (plain Lua 5.4 with a stand-in "vh"): deals, cheats, traps, services, the car they want, and every way
-- a job can end. Run: runner.exe tests/backroom_test.lua <folder of the part>
local folder = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
math.randomseed(11)
local ME = 7
local function key(name) local x = 5381; for i = 1, #name do x = (x * 33 + name:byte(i)) & 0xFFFFFF end return x + 0x1000 end
-- o: saved, set (settings), no (names of vh this menu does not have), refuse (spawning is off)
local function game(o)
  o = o or {}
  local g = {now = 100000, me = {x = 0.0, y = 0.0, z = 5.0}, cash = o.cash or 20000, saved = o.saved or {}, day = 3, wanted = 0, dead = false, mission = false, car = nil, model = key("player_story000_00"), names = {},
             ents = {}, last = 100, timers = {}, on = {}, events = {}, logs = {}, status = {}, action = {}, guns = {}, items = {}, rows = {}, marks = {}, released = {}, locked = {}, speed = 0, body = 1.0, used = {}}
  local vh = {}
  g.vh = vh
  local function name(n) g.names[key(n)] = n return key(n) end
  name("player_story000_00"); name("player_story000_01"); name("a_m_y_someone")
  local N = {
    ["PLAYER::PLAYER_PED_ID"] = function() return ME end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) local p = e == ME and (g.car and g.ents[g.car].at or g.me) or assert(g.ents[e], "coords of nothing").at; return {x = p.x, y = p.y, z = p.z} end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return g.ents[e] ~= nil end,
    ["ENTITY::IS_ENTITY_DEAD"] = function(e) if e == ME then return g.dead end return g.ents[e].dead == true end,
    ["ENTITY::GET_ENTITY_SPEED"] = function() return g.speed end,
    ["ENTITY::GET_ENTITY_HEADING"] = function(e) return g.ents[e].h or 0.0 end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function() return g.car or 0 end,
    ["PED::IS_PED_ON_FOOT"] = function() return g.car == nil end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return g.wanted end,
    ["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = function() g.wanted = 0 end,
    ["PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"] = function(_, l) g.wanted = l end,
    ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return g.day end, ["CLOCK::GET_CLOCK_HOURS"] = function() return 14 end, ["CLOCK::GET_CLOCK_MINUTES"] = function() return 5 end,
    ["CAM::IS_SCREEN_FADED_OUT"] = function() return g.dark == true end, ["STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS"] = function() return false end,
    ["VEHICLE::SET_VEHICLE_DOORS_LOCKED"] = function(e, s) g.locked[e] = s end,
    ["VEHICLE::SET_VEHICLE_IS_STOLEN"] = function(e, s) g.ents[e].stolen = s end, ["VEHICLE::IS_VEHICLE_STOLEN"] = function(e) return g.ents[e].stolen == true end,
    ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function() return g.body end, ["VEHICLE::GET_VEHICLE_ENGINE_HEALTH"] = function() return g.body end,
    ["VEHICLE::SET_VEHICLE_ENGINE_ON"] = function() end, ["VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY"] = function() return true end, ["ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY"] = function() return true end,
  }
  vh.native = function(n, ...) g.used[n] = (g.used[n] or 0) + 1; return assert(N[n], "no native " .. n)(...) end
  vh.ticks = function() return g.now end
  vh.log = function(t) assert(type(t) == "string"); g.logs[#g.logs + 1] = t end
  vh.notify = vh.log
  vh.units = function() return o.units or "metric" end
  vh.mission = function() return g.mission end
  vh.cash = function() return g.cash end
  vh.cash_take = function(a) assert(math.type(a) == "integer" and a >= 1 and a <= 20000, "take " .. tostring(a)); if g.busy or g.cash < a then return false, "another booking" end g.cash = g.cash - a return true end
  vh.cash_add = function(a) assert(math.type(a) == "integer" and a >= 1 and a <= 5000, "add " .. tostring(a)); if g.busy then return false, "another booking" end g.cash = g.cash + a return true end
  vh.give_weapon = function(p, k) assert(p == ME); if g.noguns then return false end g.guns[#g.guns + 1] = k return true end
  vh.give_item = function(h, c) if g.noitems then return false, "pockets full" end g.items[#g.items + 1] = {h, c} return true end
  vh.row = function(tab, row) g.rows[#g.rows + 1] = tab .. " " .. row; if g.norow then return false, "no row" end return true end
  vh.find_model = function(n) return name(n), "vehicle" end
  vh.model_name = function(k) local n = g.names[k]; return n and n:sub(1, 1):upper() .. n:sub(2) .. " (" .. n .. ")" or nil, "vehicle" end
  vh.model_key = function(e) return e == ME and g.model or g.ents[e].key end
  vh.road_near = function(p) if g.noroad then return nil end return {x = p.x + 3, y = p.y, z = 5.0}, 90.0 end
  local function make(k, at, h) if o.refuse then return nil end g.last = g.last + 1; g.ents[g.last] = {key = k, at = {x = at.x, y = at.y, z = at.z}, h = h}; return g.last end
  vh.spawn_vehicle = function(k, at, h) assert(h and math.abs(h) < 6.3, "a heading in radians"); g.spawned = make(k, at, h) return g.spawned end
  vh.spawn_object = function(k, at) return make(k, at) end
  vh.release = function(e) assert(g.ents[e]); g.released[e] = true return true end
  vh.marker_add = function(at) g.last = g.last + 1; g.marks[g.last] = at return g.last end
  vh.marker_remove = function(m) assert(g.marks[m], "no marker"); g.marks[m] = nil end
  vh.marker_colour, vh.marker_name = function() end, function() end
  vh.after = function(ms, f) g.timers[#g.timers + 1] = {at = g.now + ms, f = f} return #g.timers end
  vh.emit = function(e, v) g.events[#g.events + 1] = {e, v} return true end
  vh.on = function(e, f) g.on[e] = f end
  vh.on_frame = function(f) g.frame = f end
  vh.on_stop = function(f) g.stop = f end
  vh.store = {get = function(k, d) if g.saved[k] == nil then return d end return g.saved[k] end, set = function(k, v) g.saved[k] = v end}
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, g)
  for _, n in ipairs(o.no or {}) do vh[n] = nil end
  vh.has = function(n) return vh[n] ~= nil end
  vh.page = function()
    local p = {}
    for _, f in ipairs({"section", "help", "info"}) do p[f] = function() end end
    p.status = function(_, l, f) g.status[l] = f end
    p.action = function(_, l, f) g.action[l] = f end
    p.choice = function(_, l, _, _, f) g.choice = f end
    p.settings = function(_, list) g.cfg = {}; for _, d in ipairs(list) do g.cfg[d.id] = d.default end; for k, v in pairs(o.set or {}) do g.cfg[k] = v end; return g.cfg end
    return p
  end
  local f = assert(io.open(folder .. "/main.lua", "rb")); local src = f:read("a"); f:close()
  assert(load(src, "backroom", "t", setmetatable({vh = vh}, {__index = _G})))()
  function g.run(s)
    for _ = 1, s * 4 do
      g.now = g.now + 250
      if g.economy then g.on.economy("economy", {owe = 0, papers = g.economy}) end
      if g.police then g.on.police_supremacy("police_supremacy", {}) end
      local due = g.timers; g.timers = {}
      for _, t in ipairs(due) do if t.at <= g.now then t.f() else g.timers[#g.timers + 1] = t end end
      g.frame()
    end
  end
  function g.who() return g.saved[string.format("who_%X", g.model)] end
  function g.said(t) for i = #g.logs, 1, -1 do if g.logs[i]:find(t, 1, true) then return true end end return false end
  function g.sent(e) for i = #g.events, 1, -1 do if g.events[i][1] == e then return g.events[i][2] end end end
  function g.mark() local _, at = next(g.marks); return at end
  function g.nothing() return next(g.marks) == nil and next(g.prompts) == nil and next(g.lines) == nil and g.status["Running"]() == "nothing" end
  function g.offer(id, trust, price)                   -- puts that offer on today's page
    local w = g.who()
    table.insert(w.offers, 1, {id = id, seller = 1, trust = trust or 100, price = price or 1000}); w.sold[id] = nil
    for i = #w.offers, 2, -1 do if w.offers[i].id == id then table.remove(w.offers, i) end end
  end
  function g.buy(id) return g.press("market", "offer:" .. id, "Pay") end
  function g.go() local at = g.mark(); g.me = {x = at.x + 1, y = at.y, z = 5.0}; g.run(2) end
  g.run(3)
  return g
end
local SURE = {cheats = false, traps = false}
local function far(a) return math.sqrt(a.x ^ 2 + a.y ^ 2) end

-- a good deal
local g = game({set = SURE})
expect(g.apps.market and #g.page("market", "") > 6, "the page is there")
g.offer("pistol", 60, 500); expect(g.buy("pistol") == nil and g.cash == 19500, "paid first: " .. g.cash)
expect(g.mark() and far(g.mark()) >= 240 and far(g.mark()) <= 910, "the parcel is " .. math.floor(far(g.mark())) .. " m away")
g.run(1); expect(g.lines.job and g.lines.job.left == "The parcel" and g.sent("guide_to"), "a line with the time, the way is shown")
g.offer("tip"); expect(g.buy("tip") == "off: One thing at a time" and g.item("market", "", "A pistol").open == "job", "one at a time, it is on top")
expect(#g.guns == 0 and not g.use("Take the parcel"), "nothing from afar"); g.go()
expect(g.use("Take the parcel") and #g.guns == 1 and g.nothing(), "taken: the gun is yours, nothing is left over")
expect(g.sent("guide_off") and g.who().standing == 4 and g.who().deals == 1 and g.who().heat == 12, "a name and some heat")
expect(g.badges.market == 2, "two messages: " .. tostring(g.badges.market)); g.page("market", "messages"); expect(g.badges.market == 0, "read")
expect(g.item("market", "", "A pistol").right == "gone", "sold for today")
-- everything in the pool can be handed over
local function get(id, set, before)
  local x = game({set = set or SURE}); x.economy, x.police = {licence = false, gun = false, points = 8, registered = false}, true
  if before then before(x) end
  x.run(1); x.offer(id, 100, 1000); local no = x.buy(id); x.run(1)
  if x.mark() then x.go(); x.use("Take the parcel") else x.run(50) end
  return x, no
end
g = get("shotgun"); expect(#g.guns == 1, "a shotgun"); g = get("special"); expect(#g.guns == 3, "the crate: three guns")
g = get("vest"); expect(g.rows[1] == "Vitals Fill body armour now", "body armour by the menu's own row")
g = get("aid"); g.run(4); expect(#g.items == 2 and g.items[1][2] == 3 and g.items[2][2] == 2, "Gauze, then Painkillers")
g = get("licence"); expect(g.sent("forged").what == "car", "a forged licence goes to Economy")
g = get("permit"); expect(g.sent("forged").what == "gun", "a forged permit too")
g = get("points"); expect(g.sent("points_gone").points == 6 and g.nothing(), "points gone, without a parcel")
g = get("word", SURE, function(x) x.wanted = 2 end); expect(g.wanted == 0 and g.cash == 19000, "a word at headquarters: the stars go")
g = get("word", SURE, function(x) x.wanted = 4 end); expect(g.wanted == 4 and g.cash == 20000, "four stars: nobody helps, nothing paid")
g = get("word"); expect(g.cash == 20000, "no star: nothing to do")
g = get("tip"); expect(g.cash > 19000 and g.cash <= 19600, "hidden cash: " .. g.cash - 19000)
g = get("licence", SURE, function(x) x.economy.licence = true end); expect(g.cash == 20000 and not g.sent("forged"), "you have one: not sold")
-- the fast car
g = game({set = SURE}); g.offer("car", 90, 4000); g.buy("car"); local at = g.mark(); g.me = {x = at.x + 60, y = at.y, z = 5.0}; g.run(2)
expect(g.spawned and math.abs(g.ents[g.spawned].h - math.rad(90)) < 0.01, "the car stands along the road, in radians")
expect(g.ents[g.spawned].stolen and g.locked[g.spawned] == 1, "open, and reported stolen"); expect(g.status["Running"]() ~= "nothing", "not yours before you sit in it")
g.car = g.spawned; g.run(1); expect(g.nothing() and g.released[g.spawned] and g.cash == 16000, "you sit in it: it is yours")
g = game({set = SURE, refuse = true}); g.offer("car", 90, 4000); g.buy("car"); at = g.mark(); g.me = {x = at.x, y = at.y, z = 5.0}; g.run(3)
expect(g.cash == 20000 and g.nothing() and g.said("experimental spawning"), "spawning is off: the money comes back")
g = game({set = SURE, refuse = true}); g.offer("pistol"); g.buy("pistol"); g.go(); expect(g.use("Take the parcel") and #g.guns == 1, "a parcel needs no spawning")
-- cheats
g = game({set = {cheats = true, traps = false}}); g.offer("rifle", 0, 2000); g.buy("rifle"); g.go(); g.use("Take the parcel")
expect(#g.guns == 0 and g.cash == 18000 and g.said("the parcel is empty") and g.nothing() and g.who().cheated == 1, "no trust: an empty parcel, the money is gone")
g = game({set = {cheats = true, traps = false}}); g.offer("car", 0, 4000); g.buy("car"); g.go(); expect(not g.spawned and g.said("there is no car here") and g.nothing(), "and no car")
g = get("points", {cheats = true, traps = false}, nil); expect(g.sent("points_gone") ~= nil, "full trust never cheats")
local empty = 0
for _ = 1, 400 do local x = game({set = {cheats = true, traps = false}}); x.offer("pistol", 70, 20); x.buy("pistol"); x.go(); x.use("Take the parcel"); if #x.guns == 0 then empty = empty + 1 end end
expect(empty > 80 and empty < 160, "trust 70 %: " .. empty .. " of 400 are empty")
-- traps
local function traps(heat) local c, x = 0, nil
  for _ = 1, 400 do x = game({set = {cheats = false, traps = true}}); x.who().heat = heat; x.offer("tip", 100, 20); x.buy("tip"); x.go(); x.use("Take the parcel"); x.run(2); if x.wanted > 0 then c = c + 1; x.trapped = x.wanted; g = x end end
  return c end
local few, many = traps(0), traps(95)
expect(few < 30 and many > 110 and many < 210, "traps: " .. few .. " of 400 when quiet, " .. many .. " when they watch you")
expect(g.wanted == 2 and g.sent("police_called") and g.said("It was a trap") and g.nothing(), "a trap at high heat: two stars, Police Supremacy is told first")
expect(g.who().heat < 60, "after it they leave you alone for a while")
-- the ways out
local function running(id) local x = game({set = SURE}); x.offer(id or "pistol", 100, 1000); x.buy(id or "pistol"); x.run(1); return x end
g = running(); g.run(600); expect(g.nothing() and g.cash == 19000 and g.said("too late"), "time runs out: gone, and the money too")
g = running(); g.dead = true; g.on.player_died("player_died"); expect(g.nothing(), "you die: nothing is left"); g.dead = false; g.run(10); expect(g.cash == 20000, "and the money comes back once")
g = running(); g.dead = true; g.run(1); g.dead = false; g.run(20); expect(g.nothing() and g.cash == 20000, "the same without the event")
g = running(); g.mission = true; g.run(1); expect(g.nothing() and g.cash == 20000, "a mission begins: called off, paid back"); expect(g.item("market", "offer:pistol", "Pay").why == "Not during a mission", "and nothing new")
g = running(); g.stop(); expect(g.nothing() and g.cash == 20000 and g.who().owed == 0, "switched off in the middle: paid back at once")
g = running(); g.go(); g.stop(); expect(g.nothing(), "switched off beside the parcel: the prompt goes too"); for e in pairs(g.ents) do expect(g.released[e], "the case is released") end
g = running(); g.busy = true; g.stop(); local kept = g.who().owed; expect(kept == 1000 and g.cash == 19000, "the game is busy: kept for later")
g = game({saved = g.saved, cash = 0}); g.run(10); expect(g.cash == 1000 and g.who().owed == 0, "and paid after the next start")
g = running(); g.on.player_spawned("player_spawned"); g.run(10); expect(g.nothing() and g.cash == 19000, "a save was loaded: its own money counts, nothing is paid twice")
g = running(); g.press("market", "job", "Call it off"); expect(g.nothing() and g.cash == 19000, "called off by yourself: they keep it")
g = running(); g.wanted = 1; g.go(); expect(not g.use("Take the parcel") and g.said("not with the police behind you"), "not with the police behind you"); g.wanted = 0; g.run(1); expect(g.use("Take the parcel"), "then it works")
g = running(); g.noguns = true; g.go(); g.use("Take the parcel"); expect(g.nothing() and g.cash == 20000, "the game gives no gun: paid back")
g = game({set = SURE}); g.offer("points"); expect(g.item("market", "", "Points gone") == nil and g.item("market", "offer:points", "This offer is gone"), "without Economy no points can go")
g = game({set = SURE}); g.noroad = true; g.offer("pistol"); g.buy("pistol"); expect(g.cash == 20000 and g.said("no quiet place"), "no road: not sold, not paid")
g = game({set = SURE}); g.busy = true; g.offer("pistol"); g.buy("pistol"); expect(g.nothing() and g.said("not paid"), "not paid: no job")
g = game({set = SURE, cash = 10}); g.offer("pistol"); expect(g.buy("pistol") == "off: Not enough cash in your wallet", "no money, no goods")
g = game({set = SURE}); g.wanted = 1; g.offer("pistol"); expect((g.buy("pistol") or ""):find("police"), "not while wanted")
g = game({set = SURE}); g.model = key("a_m_y_someone"); g.run(3); g.offer("pistol"); expect((g.buy("pistol") or ""):find("somebody else"), "not in another body")
g.model = 0xABCD; g.run(3); g.offer("pistol"); expect(g.buy("pistol") == nil, "a body the menu does not know is let through")
-- real places
g = game({set = SURE}); g.page("market", ""); expect(g.sent("place_find")["for"] == "backroom", "places are asked for")
g.on.place_found("place_found", {["for"] = "other", list = {{name = "No", kind = "shop", x = 1, y = 1}}}); g.on.place_found("place_found", 5)
g.on.place_found("place_found", {["for"] = "backroom", list = {5, {name = "Corner shop", kind = "shop", x = 400, y = 0}}}); g.offer("pistol"); g.buy("pistol")
expect(math.abs(g.mark().x - 403) < 8 and g.said("Corner shop"), "the parcel lies at a real place")
-- the car they are looking for
local function order(set, model) local x = game({set = set or SURE}); x.who().order = {kind = 4, model = model, seller = 2, pay = 2000}; x.press("market", "order", "I bring one"); x.run(1); return x end
local function sit(x, name) x.last = x.last + 1; x.ents[x.last] = {key = x.vh.find_model(name), at = {x = 0, y = 0, z = 5}}; x.car = x.last; x.run(3); return x.last end
local function leave(x) x.ents[x.car].at = {x = x.mark().x, y = x.mark().y, z = 5}; x.run(1); x.me = x.ents[x.car].at; x.car = nil; x.run(2) end
g = order(); expect(g.mark() and g.lines.job.left == "They want: A sports car", "an order: " .. g.lines.job.left)
sit(g, "bison"); leave(g); expect(g.cash == 20000 and not g.nothing(), "a pickup is not what they want")
local car = sit(g, "sultan"); expect(g.said("that is what they are looking for"), "a sports car is"); g.ents[car].at = {x = g.mark().x, y = g.mark().y, z = 5}; g.run(1)
expect(g.cash == 20000 and g.said("get out"), "not while you sit in it"); leave(g)
expect(g.cash == 22000 and g.nothing() and g.locked[car] == 2 and g.ents[car] and not g.released[car], "paid, locked, and it stays where it is")
expect(g.press("market", "order", "I bring one") == "off: They have their car for today", "one a day")
g = order(); sit(g, "sultan"); g.body = 0.0; leave(g); expect(g.cash == 20600, "a wreck: " .. g.cash - 20000)
g = order(); sit(g, "sultan"); g.body = 500.0; leave(g); expect(g.cash == 21300, "half, on the old scale: " .. g.cash - 20000)
g = order(); g.economy = {licence = true, mine = true}; sit(g, "sultan"); leave(g); expect(g.cash == 20000 and g.said("registered to you"), "yours by the papers: not taken")
g = order(); g.economy = {licence = true, registered = true, mine = false}; sit(g, "sultan"); leave(g); expect(g.cash == 22000, "not in your name: taken")
g = order(nil, "comet7"); sit(g, "sultan"); leave(g); expect(g.cash == 20000, "one model only: the others don't count"); sit(g, "comet7"); leave(g); expect(g.cash == 22000, "that one does")
g = order(); sit(g, "sultan"); g.wanted = 2; leave(g); expect(g.cash == 20000, "not with the police behind you")
g = order(); car = sit(g, "sultan"); g.car = nil; g.run(1); g.ents[car] = nil; g.run(2); expect(not g.nothing() and g.said("that car is gone"), "the car disappears: they still want one")
g = order(); g.run(800); expect(g.nothing() and g.cash == 20000, "too late for the car")
g = order(); g.dead = true; g.on.player_died("x"); expect(g.nothing() and g.cash == 20000, "you die: over, nothing to pay back")
g = order(); g.press("market", "job", "Call it off"); expect(g.nothing(), "called off")
-- days and prices
g = game({set = SURE})
local function list(x) local t = {}; for _, i in ipairs(x.page("market", "")) do if (i.open or ""):find("^offer:") then t[#t + 1] = i.text .. i.right .. i.sub end end return t end
local first = table.concat(list(g), "|"); g.run(400); expect(table.concat(list(g), "|") == first and #list(g) == 4, "the same four all day")
local again = game({set = SURE, saved = g.saved}); expect(table.concat(list(again), "|") == first, "and after a restart")
g.who().heat = 50; g.dark = true; g.day = 4; g.run(5); expect(g.who().heat == 50, "not while the screen is dark"); g.dark = false; g.run(5)
expect(table.concat(list(g), "|") ~= first and g.who().heat == 35, "a new day: other offers, less heat")
local seen, low, high, kinds = {}, 1e9, 0, {}
for d = 1, 300 do g.day = d % 28 + 1; g.run(3); kinds[g.who().order.kind] = true
  for _, o in ipairs(g.who().offers) do assert(o.price >= 20 and o.price <= 20000 and o.trust >= 30 and o.trust <= 97, "offer " .. o.id .. " " .. o.price); if o.id == "pistol" then low, high = math.min(low, o.price), math.max(high, o.price) end end
  for _, i in ipairs(g.page("market", "")) do local id = (i.open or ""):match("^offer:(%w+)"); if id then seen[id] = true; assert(#i.text <= 24, i.text); assert(#(i.sub or "") < 60) end end end
local count = 0; for _ in pairs(seen) do count = count + 1 end
expect(count == 10 and not seen.licence and not seen.special and #kinds == 5, "300 days: " .. count .. " kinds of goods, nothing that needs Economy, no special one")
expect(low < high and low > 250 and high < 600, "a pistol costs " .. low .. " to " .. high)
g.who().standing = 100; g.day = g.day % 28 + 1; g.run(3); expect(#list(g) == 7 and g.item("market", "", "For friends") ~= nil, "a good name: six offers and the special one")
local dear, cheap = 0, 0
for d = 1, 60 do g.who().standing = 0; g.day = g.day % 28 + 1; g.run(3); for _, o in ipairs(g.who().offers) do dear = dear + o.price end
  g.who().standing = 100; g.day = g.day % 28 + 1; g.run(3); for _, o in ipairs(g.who().offers) do if o.id ~= "special" then cheap = cheap + o.price end end end
expect(cheap < dear * 0.85, "and better prices: " .. math.floor(cheap / dear * 100) .. " %")
-- two characters, nonsense in the store, an older menu
g = game({set = SURE}); g.who().standing = 50; g.model = key("player_story000_01"); g.run(3); expect(g.who().standing == 0, "the other character has a name of their own")
g = game({set = SURE}); g.offer("pistol", 100, 1000); g.buy("pistol"); g.model = key("player_story000_01"); g.on.player_spawned("x"); g.model = key("player_story000_00"); g.run(12); expect(g.cash == 20000 and g.nothing(), "changed in the middle: paid back")
local id = string.format("who_%X", key("player_story000_00"))
for _, bad in ipairs({5, "x", {offers = 5, sold = 7, msgs = 3, order = 1}, {standing = "a", heat = {}, day = 3, count = 99, offers = {5, {id = "none"}, {id = "pistol", seller = 99, price = 5}, {id = "pistol", seller = 1, price = -5}}, order = {kind = 77}, msgs = {4, {}}}}) do
  local ok, x = pcall(game, {set = SURE, saved = {[id] = bad}}); expect(ok and #list(x) == 4, "nonsense in the store: " .. (ok and "started afresh" or tostring(x)))
end
for _, e in ipairs({"economy", "police_supremacy", "place_found", "player_died", "player_spawned"}) do for _, v in ipairs({5, "x", {}, {papers = 5}}) do g.on[e](e, v) end end; expect(true, "nonsense in the events breaks nothing")
g = game({set = SURE, no = {"phone_app", "phone_badge", "mission", "marker_name", "marker_colour", "units", "row", "give_item", "road_near"}}); g.run(5); g.offer("pistol"); g.action["Buy it"](); g.choose("yes"); expect(g.cash == 20000 and g.said("no quiet place"), "an older menu: says so, takes nothing")
g = game({set = SURE, no = {"phone_app", "phone_badge"}}); g.offer("pistol", 100, 1000); g.choice(1); g.action["Buy it"](); expect(g.panel ~= nil and g.cash == 20000, "without the phone the page of the menu asks first"); g.choose("yes"); expect(g.cash == 19000, "and buys")
g = game({set = SURE, units = "imperial"}); g.offer("pistol"); g.buy("pistol"); g.run(1); expect(g.lines.job.right:find("yd") or g.lines.job.right:find("mi"), "miles for those who use them: " .. g.lines.job.right)
for l, f in pairs(g.status) do local ok, v = pcall(f); expect(ok and type(v) == "string", l .. ": " .. tostring(v)) end
g = game({set = SURE}); local before = g.used["PLAYER::PLAYER_PED_ID"]; g.run(60); expect(g.used["PLAYER::PLAYER_PED_ID"] - before <= 40, "idle: a look every two seconds")
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("backroom_test failed") end
