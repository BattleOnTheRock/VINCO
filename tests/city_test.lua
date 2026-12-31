-- City services outside the game: ambulance, bus and rail, offices, notices (plain Lua 5.4 with a stand-in "vh").
-- Run: runner.exe tests/city_test.lua <the better-life folder>
local root = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local PLACES = {{name = "Metro Station", x = 50.0, y = 0.0, kind = "transport"}, {name = "Vice City Arts Center Metro Station", x = 50.0, y = 3000.0, kind = "transport"},
                {name = "Old Bridge", x = 60.0, y = 0.0, kind = "transport"}, {name = "Train Station", x = -20000.0, y = 0.0, kind = "transport"},
                {name = "Vice City Hall", x = 0.0, y = -900.0, kind = "help"}, {name = "Vice City Hospital", x = 900.0, y = 0.0, kind = "help"}, {name = "Vice Beach Police", x = 0.0, y = 700.0, kind = "help"}}
local function game(o)
  o = o or {}
  local g = {now = 1000, minute = 9 * 60 + 33, day = 3, cash = 1000, hp = 60, max = 200, pos = {x = 0.0, y = 0.0, z = 5.0}, wanted = 0, dead = false, foot = true, speed = 0, frozen = false,
             saved = o.saved or {}, logs = {}, sent = {}, queue = {}, on = {}, timers = {}, threads = {}, status = {}, action = {}, dims = {}, last = 0, mission = false, markers = o.markers ~= false}
  local vh = {}
  local N = {
    ["PLAYER::PLAYER_PED_ID"] = function() return 7 end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return g.wanted end,
    ["ENTITY::GET_ENTITY_COORDS"] = function() return {x = g.pos.x, y = g.pos.y, z = g.pos.z} end,
    ["ENTITY::SET_ENTITY_COORDS"] = function(_, p) g.pos = {x = p.x, y = p.y, z = p.z} end,
    ["ENTITY::FREEZE_ENTITY_POSITION"] = function(_, on) g.frozen = on end, ["ENTITY::DOES_ENTITY_EXIST"] = function() return true end,
    ["ENTITY::IS_ENTITY_DEAD"] = function() return g.dead end, ["ENTITY::GET_ENTITY_SPEED"] = function() return g.speed end,
    ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end, ["ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION"] = function() return true end, ["PED::IS_PED_ON_FOOT"] = function() return g.foot end,
    ["ENTITY::GET_ENTITY_HEALTH"] = function() return g.hp end, ["ENTITY::GET_ENTITY_MAX_HEALTH"] = function() return g.max end,
    ["ENTITY::SET_ENTITY_HEALTH"] = function(_, v) assert(math.type(v) == "integer", "health is whole"); g.hp = v end,
    ["CLOCK::GET_CLOCK_HOURS"] = function() return g.minute // 60 end, ["CLOCK::GET_CLOCK_MINUTES"] = function() return g.minute % 60 end,
    ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return g.day end, ["CLOCK::GET_CLOCK_MONTH"] = function() return 4 end,
    ["CLOCK::ADD_TO_CLOCK_TIME"] = function(h, m) assert(math.type(h) == "integer" and math.type(m) == "integer", "whole minutes"); local t = g.minute + h * 60 + m; g.day, g.minute = g.day + t // 1440, t % 1440 end,
    ["MISC::GET_RAIN_LEVEL"] = function() return g.rain or 0 end,
  }
  vh.native = function(name, ...) if N[name] then return N[name](...) end return false end
  vh.ticks = function() return g.now end
  vh.joaat = function(name) return #name end
  vh.log = function(t) g.logs[#g.logs + 1] = t end
  vh.notify = vh.log
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, g)
  vh.has = function(p) return p ~= "units" and p ~= "paused" and p ~= "marker_add_for" end
  vh.mission = function() return g.mission end
  vh.dim = function(a) g.dims[#g.dims + 1] = a end
  vh.cash = function() return g.cash end
  vh.cash_take = function(a) assert(math.type(a) == "integer" and a >= 1, "whole dollars: " .. tostring(a)); if a > g.cash then return false, "not enough" end g.cash = g.cash - a; return true end
  vh.cash_add = function(a) assert(math.type(a) == "integer" and a >= 1); g.cash = g.cash + a; return true end
  vh.road_near = function(p) if g.noroad then return nil end return {x = p.x + 30, y = p.y, z = 4.0}, 90.0 end
  vh.store = {get = function(k, d) if g.saved[k] == nil then return d end return g.saved[k] end, set = function(k, v) g.saved[k] = v end}
  vh.on = function(e, fn) local first = g.on[e]; g.on[e] = first and function(...) first(...) fn(...) end or fn end      -- as in the menu: all who listen hear it
  vh.read_file = function(name) local f = assert(io.open(root .. "/parts/city-services/" .. name, "rb")); local t = f:read("a"); f:close(); return t end
  vh.model_key = function() return 1 end
  vh.find_model = function() return 1 end        -- experimental spawning is off here: nothing can be placed, the short way is taken
  vh.spawn_vehicle = function() return nil end
  vh.nearby_vehicles = function() return {} end
  vh.nearby_people = function() return {} end
  vh.world_to_screen = function() return nil end
  vh.emit = function(e, v)
    g.sent[#g.sent + 1] = {e, v}
    if e == "place_find" and g.markers then
      local kinds, list = {}, {}
      for _, k in ipairs(v.kinds) do kinds[k] = true end
      for _, p in ipairs(PLACES) do
        local fits = false
        for _, w in ipairs(v.words) do fits = fits or p.name:lower():find(w, 1, true) ~= nil end
        if kinds[p.kind] and (fits or p.name == "Old Bridge") then list[#list + 1] = p end
      end
      g.queue[#g.queue + 1] = {"place_found", {["for"] = v["for"], list = list}}
    elseif e == "ambulance" and g.injuries then g.hp = 120; g.queue[#g.queue + 1] = {"ambulance_done", {}} end
  end
  vh.on_frame = function() end
  vh.paused = function() return g.paused == true end
  vh.every = function(ms, fn) g.timers[#g.timers + 1] = {fn = fn, every = ms, at = g.now + ms} end
  vh.after = function(ms, fn) g.threads[#g.threads + 1] = {co = coroutine.create(fn), at = g.now + ms} end
  vh.wait = function(ms) coroutine.yield(ms) end
  vh.on_stop = function(fn) g.stop = fn end
  vh.page = function()
    local p = {}
    for _, k in ipairs({"section", "help", "info"}) do p[k] = function() end end
    p.action = function(_, l, fn) g.action[l] = fn end
    p.status = function(_, l, fn) g.status[l] = fn end
    return p
  end
  function g.run(s)
    for _ = 1, s * 20 do
      g.now = g.now + 50
      local q = g.queue; g.queue = {}
      for _, e in ipairs(q) do if g.on[e[1]] then g.on[e[1]](e[1], e[2]) end end
      for _, t in ipairs(g.timers) do if g.now >= t.at then t.at = g.now + t.every; t.fn() end end
      local list = g.threads; g.threads = {}
      for _, t in ipairs(list) do
        if g.now >= t.at then
          local ok, ms = coroutine.resume(t.co)
          assert(ok, ms)
          if coroutine.status(t.co) ~= "dead" then t.at = g.now + ms; g.threads[#g.threads + 1] = t end
        else g.threads[#g.threads + 1] = t end
      end
    end
  end
  function g.look(path) g.page("city", path); g.run(1); return g.page("city", path) end
  function g.said(t) for _, l in ipairs(g.logs) do if l:find(t, 1, true) then return true end end return false end
  function g.out(name) for i = #g.sent, 1, -1 do if g.sent[i][1] == name then return g.sent[i][2] end end end
  local f = assert(io.open(root .. "/parts/city-services/main.lua", "rb")); local text = f:read("a"); f:close()
  assert(load(text, "=city", "t", setmetatable({vh = vh}, {__index = _G})))()
  return g
end

-- the ambulance
local g = game()
g.press("city", "emergency", "Call an ambulance")
expect(g.item("city", "emergency", "Call an ambulance").why == "It is on its way", "called once")
g.run(14); expect(g.hp == 60 and g.cash == 1000 and g.line:find("Ambulance"), "nothing before 15 s: " .. g.line)
g.run(24); expect(g.hp == 200 and g.cash == 780, "without Injuries: health filled, $220 out of the wallet")
expect(g.dims[#g.dims] == 0 and next(g.lines) == nil and g.status.Ambulance() == "not called", "light again, the line is gone")
expect(g.press("city", "emergency", "Call an ambulance") == "off: You are not hurt", "not for the healthy")
g = game(); g.injuries = true; g.on.economy("economy", {owe = 0}); g.action["Call an ambulance ($220)"](); for _ = 1, 40 do g.run(1); g.on.economy("economy", {owe = 0}) end
local b = g.out("bill"); expect(b and b.amount == 220 and b.kind == "medical" and g.cash == 1000 and g.hp == 120, "with Injuries and Economy: they heal, a medical bill")
local bills = 0; for _, e in ipairs(g.sent) do if e[1] == "bill" then bills = bills + 1 end end; expect(bills == 1, "one bill")
g = game(); g.cash = 50; g.action["Call an ambulance ($220)"](); g.run(40); expect(g.cash == 0 and g.said("written off"), "little money: helped all the same")
g = game(); g.action["Call an ambulance ($220)"](); g.run(1); g.pos.x = 500.0; g.run(40); expect(g.hp == 60 and g.line:find("where you called"), "walked away: it looks for you")
g.pos.x = 10.0; g.run(5); expect(g.hp == 200, "back again: it helps")
g = game(); g.action["Call an ambulance ($220)"](); g.run(1); g.pos.x = 500.0; g.run(130); expect(g.cash == 1000 and g.said("did not find you"), "never found: nothing to pay")
g = game(); g.action["Call an ambulance ($220)"](); g.wanted = 1; g.run(1); expect(g.said("turns back") and g.cash == 1000, "wanted: it turns back")
g.action["Call an ambulance ($220)"](); expect(g.said("Not while the police are after you"), "and does not come")
g = game(); g.action["Call an ambulance ($220)"](); g.dead = true; g.on.player_died(); g.run(40); expect(g.cash == 1000 and g.hp == 60 and next(g.lines) == nil, "dead: too late, nothing to pay")
g = game(); g.mission = true; g.action["Call an ambulance ($220)"](); expect(g.said("Not in a mission"), "not in a mission")
g = game(); g.dead = true; expect(g.item("city", "emergency", "Call an ambulance").why == "Not while you are dead", "not while dead, and the reason is said")

-- bus and rail
g = game(); g.look("rail")
expect(g.item("city", "rail", "Metro Station").right == "09:40", "the station here, the next one leaves at 09:40")
expect(g.item("city", "rail", "Old Bridge") == nil, "a bridge is no station")
local to = g.item("city", "rail", "Arts Center Metro")
expect(to and #to.text <= 24 and to.right == "$4" and to.sub:find("North: 3.0 km, 9 min", 1, true), "where to: " .. to.text .. ", " .. to.sub .. ", " .. to.right)
expect(to.confirm:find("leaves 09:40, arrives 09:49", 1, true), to.confirm)
expect(g.item("city", "rail", "Train Station").right == "$6", "far away: $6 at most")
to.on(); expect(g.press("city", "rail", "Train Station") == "off: You are on the way", "one ride at a time"); g.run(10)
expect(g.cash == 996 and g.minute == 9 * 60 + 49, "$4, and the clock went on to " .. g.minute // 60 .. ":" .. g.minute % 60)
expect(not g.frozen and g.dims[#g.dims] == 0 and g.pos.x == 74 and g.pos.y == 3000 and g.pos.z < 6, "beside the road at the station, free to move")
g = game(); g.pos.x = 45.0; g.look("rail"); PLACES[2].y = 2000.0; g.look("rail"); g.run(4); g.look("rail")
g.press("city", "rail", "Arts Center"); g.run(10); expect(g.cash == 996 and g.saved.change == 1, "$3.50: four dollars, fifty cents on the card")
expect(g.item("city", "rail", "Travel card") ~= nil, "the change is shown"); g.look("rail"); g.press("city", "rail", "Metro Station")
g = game({saved = {change = 1}}); g.look("rail"); g.press("city", "rail", "Arts Center"); g.run(10); expect(g.cash == 997 and g.saved.change == 0, "the change pays the next one")
g = game(); g.look("rail"); g.press("city", "rail", "Day pass"); expect(g.cash == 990, "a day pass is $10"); g.press("city", "rail", "Arts Center"); g.run(10); expect(g.cash == 990, "rides are free then")
g.minute, g.day = 5, 4; g.look("rail"); expect(g.item("city", "rail", "Day pass").right == "$10", "until midnight")
g = game({saved = {change = 1}}); g.look("rail"); g.noroad = true; local was = g.pos.x; g.press("city", "rail", "Arts Center"); g.run(25)
expect(g.cash == 1000 and g.saved.change == 1 and g.pos.x == was and not g.frozen and g.minute == 573, "no road there: back again, with the money")
g = game(); g.look("rail"); g.press("city", "rail", "Arts Center"); g.run(1.2); expect(g.frozen, "on the way"); g.stop(); g.run(5)
expect(not g.frozen and g.cash == 1000 and g.pos.y == 0 and g.dims[#g.dims] == 0, "switched off on the way: where you were, with the money")
g = game(); g.look("rail"); g.press("city", "rail", "Arts Center"); g.run(1.2); g.on.player_spawned(); g.run(5); expect(not g.frozen and g.pos.y == 2000, "a load on the way: the new game is left alone")
g = game(); g.look("rail"); g.foot = false; expect(g.press("city", "rail", "Arts Center"):find("vehicle"), "not from a car")
g = game(); g.cash = 2; g.look("rail"); g.press("city", "rail", "Arts Center"); g.run(5); expect(g.cash == 2 and g.pos.y == 0 and g.said("no ticket"), "no money, no ride")
g = game(); g.pos.x = 400.0; g.look("rail"); expect(g.item("city", "rail", "No station here") ~= nil, "too far from one"); g.press("city", "rail", "Metro Station"); expect(g.out("guide_to").name == "Metro Station", "it leads you there")
g = game({markers = false}); g.look("rail"); g.run(3); expect(g.item("city", "rail", "Needs the part Map markers") ~= nil, "says what it needs")
g = game(); g.action["Take the bus or train"](); g.run(2); expect(g.panel and g.panel.kind == "decide", "without a phone: a question"); g.choose("50_2000"); g.run(10); expect(g.pos.y == 2000, "and off you go")

-- offices and notices
g = game(); g.look("offices")
expect(g.item("city", "offices", "Town hall").sub == "open until 17:00" and g.item("city", "offices", "Police station").sub == "open day and night", "opening hours")
g.minute = 18 * 60; expect(g.item("city", "offices", "Tax office").sub == "closed, opens at 09:00", "closed in the evening")
g.press("city", "office:hall", "Lead me there"); expect(g.out("guide_to").name == "Vice City Hall", "the way to the town hall")
g.press("city", "office:mvo", "Licences and papers"); expect(g.opened[1] == "economy.papers", "a link to the licences")
g.press("city", "office:police", "My police record"); expect(g.opened[1] == "phone.docs" and g.opened[2] == "d:police-supremacy|record", "a link to a document")
expect(g.item("city", "office:tax", "Needs the part") == nil and g.item("city", "office:tax", "No such place") == nil, "no tax office on the map: nothing about it")
PLACES[#PLACES + 1] = {name = "Bancarrotas Tax Office", x = 0.0, y = 2000.0, kind = "help"}
PLACES[#PLACES + 1] = {name = "Vice City International Airport Metromover Stati", x = 50.0, y = -9000.0, kind = "train", ground = 33.0}
g = game(); g.look("offices"); g.press("city", "office:tax", "Lead me there"); expect(g.out("guide_to").name == "Bancarrotas Tax Office", "one on the map: the way there")
g.look("rail"); expect(g.item("city", "rail", "International Airport") ~= nil, "a station whose long name is cut off"); g.press("city", "rail", "International Airport"); g.run(10); expect(g.pos.y == -9000 and g.cash == 994, "and there is a ride to it for $6")
PLACES[#PLACES], PLACES[#PLACES - 1] = nil, nil
g = game(); expect(g.item("city", "notices", "Nothing to report") ~= nil, "no news is no news")
g.on.economy("economy", {owe = 80, late = true, points = 9, papers = {suspended = false}}); g.on.day_line("day_line", {from = "Body", text = "food 80 %, water 12 %, rest 5 %"}); g.on.day_line("day_line", {from = "Wounds", text = "Broken leg"}); g.rain = 0.9
expect(g.item("city", "notices", "A bill is late").right == "$80" and g.item("city", "notices", "Licence points").right == "9", "a late bill and points")
expect(g.item("city", "notices", "You are thirsty") and g.item("city", "notices", "You need sleep").tone == "bad" and not g.item("city", "notices", "You are hungry"), "only what is low")
expect(g.item("city", "notices", "You are hurt").sub == "Broken leg" and g.item("city", "notices", "It is 09:33").right == "heavy rain", "wounds and the weather")
g.press("city", "notices", "A bill is late"); expect(g.opened[1] == "economy.bank", "which leads to the bank")
for _, bad in ipairs({5, {}, {["for"] = "city-services.rail", list = {5, {}, {name = 3}}}}) do g.on.place_found("place_found", bad); g.on.economy("economy", bad); g.on.day_line("day_line", bad); g.on.contacts("contacts", bad) end
for _, path in ipairs({"", "emergency", "rail", "offices", "notices", "office:tax", "office:hospital", "nonsense"}) do expect(g.page("city", path) ~= nil, "page " .. path .. " after nonsense") end
g.on.contacts("contacts", {from = "car-care", list = {{id = "service"}}}); g.press("city", "emergency", "Roadside service"); expect(g.opened[1] == "phone.contacts", "a link to the roadside service")
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("city_test failed") end
