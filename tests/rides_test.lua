-- The part Rides outside the game: a small world in which the cab really drives, people really sit down, and vh.wait waits
-- (plain Lua 5.4). Run: lua.exe tests/rides_test.lua <the folder parts/rides>
-- Each native is held against menu/luanatives.h: its name, how many arguments, and what kind each one is.
local folder = arg[1]
local here = arg[0]:match("^(.*[/\\])") or ""
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local function slurp(name) local f = assert(io.open(name, "rb")); local t = f:read("a"); f:close(); return t end
local SIG = {}
for name, sig in slurp(here .. "../menu/luanatives.h"):gmatch('{"([%w_:]+)",%s*0x%x+ull,%s*"(%w*)"}') do SIG[name] = sig end
local KIND = {E = function(v) return v == nil or math.type(v) == "integer" end, V = function(v) return type(v) == "table" and type(v.x) == "number" and type(v.y) == "number" and type(v.z) == "number" end,
  f = function(v) return type(v) == "number" end, i = function(v) return math.type(v) == "integer" end, h = function(v) return math.type(v) == "integer" end, b = function(v) return type(v) == "boolean" end, a = function() return true end}

local ME = 7
local function world(store)
  local w = {now = 1000, store = store or {}, cash = 1000, clock = 600, timers = {}, last = 0, on = {}, queue = {}, sent = {}, said = {}, logs = {}, stops = {}, marks = {}, released = {}, deleted = {},
             e = {[ME] = {ped = true, x = 1010.0, y = 1005.0, z = 5.0, h = 0.0}}, next = 100, count = {}, roads = true, spawns = true, bad = {}, tick_ = 0}
  local vh, N = {}, {}
  local function id() w.last = w.last + 1 return w.last end
  local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  w.dist = dist
  local function seatOf(p) for i, c in pairs(w.e) do for s, q in pairs(c.seats or {}) do if q == p then return i, s end end end end
  w.seatOf = seatOf
  local function sit(p, car, seat) local c, s = seatOf(p); if c then w.e[c].seats[s] = nil end; w.e[car].seats[seat] = p end
  local function out(p) local c, s = seatOf(p); if c then w.e[c].seats[s] = nil; w.e[p].x, w.e[p].y = w.e[c].x + 2, w.e[c].y end end
  w.sit, w.out = sit, out
  -- the game
  N["PLAYER::PLAYER_PED_ID"] = function() return w.me or ME end
  N["PLAYER::GET_PLAYER_INDEX"] = function() return 0 end
  N["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return w.stars or 0 end
  N["PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY"] = function(_, e) return w.aim == e end
  N["ENTITY::DOES_ENTITY_EXIST"] = function(e) return w.e[e] ~= nil end
  N["ENTITY::IS_ENTITY_DEAD"] = function(e) return w.e[e] == nil or w.e[e].dead == true end
  N["ENTITY::GET_ENTITY_COORDS"] = function(e) local c = seatOf(e); local o = w.e[c or e] or {x = 0.0, y = 0.0, z = 0.0}; return {x = o.x, y = o.y, z = o.z} end
  N["ENTITY::GET_ENTITY_HEADING"] = function(e) return w.e[e].h end
  N["ENTITY::GET_ENTITY_SPEED"] = function(e) return w.e[e] and w.e[e].v or 0.0 end
  N["ENTITY::SET_ENTITY_COORDS"] = function(e, p) local o = w.e[e]; o.x, o.y, o.z = p.x, p.y, p.z; o.v = 0.0; w.moved = (w.moved or 0) + 1 end
  N["ENTITY::SET_ENTITY_HEADING"] = function(e, h) w.e[e].h = h; if math.abs(h) > 6.2832 then w.bad[#w.bad + 1] = "heading in degrees: " .. h end end
  N["ENTITY::FREEZE_ENTITY_POSITION"] = function(e, on) w.e[e].frozen = on end
  N["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = function(e) return w.e[e].hurt == true end
  N["PED::GET_VEHICLE_PED_IS_USING"] = function(p) return (seatOf(p)) end
  N["PED::SET_PED_INTO_VEHICLE"] = function(p, c, s) sit(p, c, s) end
  N["PED::IS_PED_JACKING"] = function() return w.jacking == true end
  N["PED::IS_PED_SHOOTING"] = function() return w.shooting == true end
  N["PED::IS_PED_FLEEING"] = function() return false end
  N["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(c, s) return w.e[c] and w.e[c].seats[s] end
  N["VEHICLE::IS_VEHICLE_SEAT_FREE"] = function(c, s) return w.e[c].seats[s] == nil end
  N["VEHICLE::BRING_VEHICLE_TO_HALT"] = function(c) w.e[c].v = 0.0; w.e[c].goal = nil end
  N["TASK::TASK_VEHICLE_DRIVE_TO_COORD"] = function(p, c, to, v) w.e[c].goal, w.e[c].top, w.drives = to, v, (w.drives or 0) + 1; w.e[p].wander = nil end
  N["TASK::SET_DRIVE_TASK_CRUISE_SPEED"] = function(p, v) local c = seatOf(p); if c then w.e[c].top = v end end
  N["TASK::TASK_VEHICLE_DRIVE_WANDER"] = function(p) w.e[p].wander = true end
  N["TASK::CLEAR_PED_TASKS"] = function(p) local c, s = seatOf(p); if c and s == -1 then w.e[c].goal = nil end end
  N["TASK::TASK_ENTER_VEHICLE"] = function(p, c, _, s) if not w.doorStuck then w.e[p].enter = {c, s, w.now + 3000} end end
  N["TASK::TASK_LEAVE_ANY_VEHICLE"] = function(p) if not (w.stay and p == ME) then w.e[p].leave = w.now + 1500 end end
  N["TASK::TASK_FLEE_PED"] = function(p) w.e[p].flees = true end
  N["CAM::GET_GAMEPLAY_CAM_ROT"] = function() return {x = 0.0, y = 0.0, z = 0.0} end
  N["HUD::IS_WAYPOINT_ACTIVE"] = function() return w.way ~= nil end
  N["MAP::_GET_WAYPOINT_COORDS"] = function() return w.way or {x = 0.0, y = 0.0, z = 0.0} end
  N["CLOCK::GET_CLOCK_HOURS"] = function() return w.clock // 60 % 24 end
  N["CLOCK::GET_CLOCK_MINUTES"] = function() return w.clock % 60 end
  N["CLOCK::ADD_TO_CLOCK_TIME"] = function(h, m) w.clock = w.clock + h * 60 + m end
  vh.native = function(name, ...)
    local sig = assert(SIG[name], "no such native: " .. name)
    local a = table.pack(...)
    local want = #sig - 1
    assert(a.n == want, name .. ": " .. a.n .. " arguments, " .. want .. " wanted")
    for i = 1, want do local k = sig:sub(i + 1, i + 1); assert((KIND[k] or KIND.a)(a[i]), name .. ": argument " .. i .. " is " .. tostring(a[i]) .. ", wanted " .. k) end
    if w.lacks == name then error(name .. ": this build has no handler") end
    w.count[name] = (w.count[name] or 0) + 1
    w.natives = (w.natives or 0) + 1
    if N[name] then return N[name](...) end
    if sig:sub(1, 1) == "b" then return false end
    if sig:sub(1, 1) ~= "v" then return 0 end
  end
  -- the menu
  vh.joaat = function(t) local x = 0 for i = 1, #t do x = (x * 33 + t:byte(i)) & 0xFFFFFFFF end return x end
  vh.log = function(...) w.logs[#w.logs + 1] = table.concat({...}, " ") end
  vh.notify = function(t) assert(type(t) == "string"); w.said[#w.said + 1] = t end
  vh.ticks = function() return w.now end
  vh.units = function() return w.units or "metric" end
  vh.mission = function() return w.mission or false end
  vh.store = {get = function(k, d) if w.store[k] == nil then return d end return w.store[k] end, set = function(k, v) w.store[k] = v end}
  vh.read_file = function(name) if name == "whose.lua" then return slurp(folder .. "/whose.lua") end end      -- stage.lua stays away: the ring of spot()
  vh.model_key = function() return 1 end
  vh.model_name = function() return w.model or "", "ped" end      -- who is played: "player_jason", "player_lucia", else somebody
  local function run(t, co)
    local ok, ms = coroutine.resume(co)
    if not ok then w.bad[#w.bad + 1] = tostring(ms) end
    if ok and coroutine.status(co) == "suspended" then w.timers[id()] = {co = co, at = w.now + ms} end
  end
  vh.wait = function(ms) assert(coroutine.isyieldable(), "vh.wait outside a timer"); coroutine.yield(ms) end
  vh.after = function(ms, fn) local i = id(); w.timers[i] = {fn = fn, at = w.now + ms}; return i end
  vh.every = function(ms, fn) local i = id(); w.timers[i] = {fn = fn, at = w.now + ms, every = ms}; return i end
  vh.cancel = function(i) local was = w.timers[i]; w.timers[i] = nil; return was ~= nil end
  vh.on = function(name, fn) w.on[#w.on + 1] = {name, fn} end
  vh.emit = function(name, v) w.queue[#w.queue + 1] = {name, v}; w.sent[#w.sent + 1] = {name, v} return true end
  vh.on_stop = function(fn) w.stops[#w.stops + 1] = fn end
  vh.cash = function() return w.cash end
  vh.cash_take = function(s) assert(math.type(s) == "integer" and s >= 1); if w.noTake or w.cash < s then return false, "refused" end w.cash = w.cash - s return true end
  vh.cash_add = function(s) assert(math.type(s) == "integer" and s >= 1 and s <= 5000); if w.noAdd then return false, "the wallet is full" end w.cash = w.cash + s return true end
  vh.dim = function(a) w.dark = a > 0 end
  vh.vehicle_parts = function() return {1, 2, 3, w.sign}, true end
  vh.add_part = function(_, id) w.sign = id return true end
  vh.marker_add = function(p) assert(KIND.V(p)); local i = id(); w.marks[i] = p return i end
  vh.marker_add_for = function(e) assert(w.e[e]); local i = id(); w.marks[i] = e return i end
  vh.marker_remove = function(i) assert(w.marks[i], "a marker that is not there"); w.marks[i] = nil end
  vh.marker_move, vh.marker_colour, vh.marker_name = function() end, function() end, function() end
  vh.world_to_screen = function(_, y) if y > w.e[ME].y then return 0.5, 0.5 end end      -- the camera looks north
  vh.find_model = function(name) return ({stanierg2 = 1, minivan = 2, tailgater2 = 3, vstr = 4, schafters = 5})[name] or name:find("^[as]_") and 50 or nil end
  -- roads every 100 m, both ways; their heading comes in degrees
  vh.road_near = function(p)
    if not w.roads or w.noRoadAt and dist(p, w.noRoadAt) < 1000 then return nil end
    local x, y = math.floor(p.x / 100 + 0.5) * 100.0, math.floor(p.y / 100 + 0.5) * 100.0
    if math.abs(x - p.x) < math.abs(y - p.y) then return {x = x, y = p.y, z = 5.0}, 180.0 end
    return {x = p.x, y = y, z = 5.0}, 270.0
  end
  local function spawn(o) if not w.spawns then return nil end w.next = w.next + 1; w.e[w.next] = o return w.next end
  vh.spawn_vehicle = function(k, p, h)
    if math.abs(h) > 6.2832 then w.bad[#w.bad + 1] = "spawned with degrees" end
    w.spawnedAt = {x = p.x, y = p.y, d = dist(p, w.e[ME]), h = h}
    if w.refuse == k then return nil end
    return spawn({x = p.x, y = p.y, z = p.z, h = h, v = 0.0, seats = {}, model = k})
  end
  vh.spawn_ped = function(_, p, h) if w.noPeds then return nil end return spawn({ped = true, x = p.x, y = p.y, z = p.z, h = h}) end
  vh.release = function(e) assert(e and not w.released[e], "released twice or nothing"); w.released[e] = true return true end
  vh.delete = function(e) w.deleted[e] = true; w.e[e] = nil return true end
  dofile(here .. "panels_stub.lua")(vh, w)
  w.vh = vh
  vh.has = function(path) local t = vh; for part in path:gmatch("[^.]+") do t = type(t) == "table" and t[part] or nil end return t ~= nil end
  vh.page = function(title)
    local p = {}
    w.page_ = {actions = {}, status = {}}
    p.section, p.help = function() end, function() end
    p.action = function(_, l, fn) w.page_.actions[l] = fn end
    p.status = function(_, l, fn) w.page_.status[l] = fn end
    p.settings = function(_, list) local v = {}; for _, e in ipairs(list) do v[e.id] = e.default end; w.cfg = v return v end
    return p
  end
  -- a quarter of a second of the world
  function w.step()
    w.now, w.tick_ = w.now + 250, w.tick_ + 1
    if w.tick_ % 8 == 0 then w.clock = w.clock + 1 end
    for i, c in pairs(w.e) do
      if c.seats and c.goal and not c.frozen and c.seats[-1] and not w.jam then
        local d = dist(c, c.goal)
        c.v = math.min(c.top, d)
        if w.wall and d - c.v / 4 < w.wall then c.v = 0.0 end      -- the road ends there
        if d > 3 and c.v > 0 then c.x, c.y = c.x + (c.goal.x - c.x) / d * c.v / 4, c.y + (c.goal.y - c.y) / d * c.v / 4 else c.v = 0.0 end
      elseif c.seats then c.v = 0.0 end
      if c.enter and w.now >= c.enter[3] then sit(i, c.enter[1], c.enter[2]); c.enter = nil end
      if c.leave and w.now >= c.leave then out(i); c.leave = nil end
    end
    local q = w.queue; w.queue = {}
    for _, e in ipairs(q) do for _, o in ipairs(w.on) do if o[1] == e[1] then o[2](e[1], e[2]) end end end
    local due = {}
    for i, t in pairs(w.timers) do if t.at <= w.now then due[#due + 1] = i end end
    table.sort(due)
    for _, i in ipairs(due) do
      local t = w.timers[i]
      if t then
        if t.every then t.at = w.now + t.every else w.timers[i] = nil end
        run(t, t.co or coroutine.create(t.fn))
      end
    end
  end
  function w.tick(seconds) for _ = 1, seconds * 4 do w.step() end end
  function w.till(what, most) for _ = 1, (most or 120) * 4 do if what() then return true end w.step() end return what() end
  function w.heard(text) for _, l in ipairs(w.said) do if l:find(text, 1, true) then return l end end end
  function w.state() for i = #w.sent, 1, -1 do if w.sent[i][1] == "ride" then return w.sent[i][2].state end end end
  function w.cab() for i, c in pairs(w.e) do if c.seats and not w.released[i] and i ~= w.own then return i, c, c.seats[-1] end end end
  -- nothing of a ride is left behind
  function w.clean()
    local why = {}
    if next(w.marks) then why[#why + 1] = "a marker" end
    if next(w.prompts) or w.panel then why[#why + 1] = "a prompt or question" end
    if next(w.lines) then why[#why + 1] = "a line" end
    if w.dark then why[#why + 1] = "darkness" end
    for i, c in pairs(w.e) do
      if i ~= ME and i ~= w.own and not w.released[i] then why[#why + 1] = "entity " .. i end
      if c.frozen then why[#why + 1] = "frozen " .. i end
    end
    for _, t in pairs(w.timers) do if t.every == 250 then why[#why + 1] = "the timer" end end
    for _, b in ipairs(w.bad) do why[#why + 1] = b end
    return #why == 0, table.concat(why, "; ")
  end
  local env = setmetatable({vh = vh}, {__index = _G})
  assert(load(slurp(folder .. "/main.lua"), "=rides", "t", env))()
  w.step()
  return w
end
local function clean(w, what) local ok, why = w.clean(); expect(ok, what .. ": nothing is left" .. (ok and "" or ": " .. why)) end
local GOAL = {x = 3000.0, y = 1030.0, z = 0.0}
local function order(w, car)                     -- on the phone: the waypoint, a car, yes
  w.way = w.way or GOAL
  assert(w.item("app", "way", car or "Cab").confirm, "an order asks first")
  return w.press("app", "way", car or "Cab")
end
local function came(w) return w.till(function() return next(w.prompts) ~= nil end, 200) end
local function aboard(w) order(w); assert(came(w), "the cab did not come"); w.use("Get in"); assert(w.till(function() return w.state() == "riding" end, 30), "not aboard") return w end

-- ---------------------------------------------------------------------------------------------------- the good way
do
  local w = world()
  expect(w.item("app", "", "Your waypoint").why ~= nil, "no waypoint: the row says so")
  w.way = GOAL
  local p = w.page("app", "way")
  expect(p[1].right == "2.6 km" and #p == 6, "the page: the way and three cars (" .. p[1].right .. ")")
  local cab, comfort, luxury = w.item("app", "way", "Cab"), w.item("app", "way", "Comfort"), w.item("app", "way", "Luxury")
  local function sum(i) return tonumber(i.right:match("%d+")) end
  expect(sum(cab) < sum(comfort) and sum(comfort) < sum(luxury) and cab.sub:find("Here in about"), "prices rise with the class: " .. cab.right .. " " .. comfort.right .. " " .. luxury.right)
  order(w)
  w.tick(1)
  local id, c, driver = w.cab()
  expect(c and driver and c.model == 1, "a cab with a driver at the wheel")
  expect(w.spawnedAt.d >= 119 and w.spawnedAt.d <= 201 and w.spawnedAt.y <= 1005, string.format("placed %.0f m away, behind the camera", w.spawnedAt.d))
  expect(#w.bad == 0, "headings are radians" .. (w.bad[1] and ": " .. w.bad[1] or ""))
  expect(w.lines.ride and w.lines.ride.left == "Your cab is coming", "a line shows how far it is")
  expect(w.item("app", "", "Call off the cab") and w.page("app", "way")[3].why == "You have a cab already", "one cab at a time")
  expect(came(w) and w.cash == 1000, "it stops and offers the door, nothing is paid yet")
  expect(w.dist(c, w.e[ME]) < 40, string.format("%.0f m from you", w.dist(c, w.e[ME])))
  w.use("Get in"); w.tick(4)
  local _, seat = w.seatOf(ME)
  expect(seat == 2 and w.cash == 1000 - sum(cab), "you sit in the back and have paid " .. cab.right)
  expect(w.lines.ride.mid == "your waypoint" and w.lines.ride.progress, "the line counts the way down")
  expect(w.item("app", "", "Skip the ride") and w.item("app", "", "Get out here"), "the phone offers the same on the way")
  expect(w.till(function() return w.state() == "done" end, 400), "it arrives")
  expect(w.dist(w.e[ME], GOAL) < 60 and not w.seatOf(ME), string.format("you stand %.0f m from the goal", w.dist(w.e[ME], GOAL)))
  expect(w.e[driver].wander == true, "the cab drives off")
  expect(w.cash == 1000 - sum(cab), "nothing more was paid")
  clean(w, "after the ride")
  -- the rating
  expect(w.badges.app == 1 and w.item("app", "", "Rate your driver"), "the driver waits for a rating")
  w.press("app", "rate", "Stars", -1); w.press("app", "rate", "Tip", 1); w.press("app", "rate", "Tip", 1)
  expect(w.item("app", "rate", "Send").confirm == "Give a tip of $10?", "a tip is asked for once more")
  local before = w.cash
  w.press("app", "rate", "Send")
  expect(w.cash == before - 10 and w.store.rides[1].stars == 4 and w.badges.app == 0, "4 stars and $10")
  expect(w.item("app", "", "your waypoint").sub:find("4 of 5 stars"), "the last ride is there to take again")
  w.e[ME].x = 1010.0
  expect(w.press("app", w.item("app", "", "your waypoint").open, "Luxury") == true or w.till(function() return w.state() == "ordered" end, 2), "again, in a luxury car")
  w.tick(1); local _, l = w.cab()
  expect(l and l.model == 5, "which is another model")
  for _, fn in ipairs(w.stops) do fn() end
  clean(w, "switched off while it comes")
end
do                                               -- a store that comes back, six rides, nonsense in it
  local list = {{name = "A", x = 1, y = 2, stars = 3, who = "Kim"}, 5, {name = 7}, {x = "a"}}
  for i = 1, 7 do list[#list + 1] = {name = "P" .. i, x = i, y = 1, class = "nope"} end
  local w = world({rides = list, owed = "x"})
  local rows = 0
  for _, it in ipairs(w.page("app", "")) do if type(it) == "table" and it.open and it.open:find("^to:") then rows = rows + 1 end end
  expect(rows == 5, "five rides at most, nonsense in the store is left out (" .. rows .. ")")
end
-- ---------------------------------------------------------------------------------------------------- skip, and out early
do
  local w = aboard(world())
  local clock = w.clock
  w.use("Skip the ride or get out")
  expect(w.panel and w.panel.kind == "call", "one key offers both")
  w.choose("yes"); w.tick(2)
  expect(w.dark == true, "the screen goes dark")
  expect(w.till(function() return w.state() == "done" end, 30) and w.dist(w.e[ME], GOAL) < 60, "you are near the goal")
  expect(w.clock - clock >= 12, "the clock moved on by " .. w.clock - clock .. " minutes")
  clean(w, "after skipping")
end
do
  local w = world()
  w.noRoadAt = GOAL
  aboard(w)
  local id = w.cab()
  w.press("app", "", "Skip the ride")
  expect(w.till(function() return w.heard("no road was found there") end, 15) and w.seatOf(ME) == id and not w.dark, "skipping to where no road is known: back in the street, the cab drives on")
  expect(w.dist(w.e[id], w.e[ME]) < 1000 and not w.e[id].frozen, "and it is free again")
  expect(w.item("app", "", "Skip the ride").why ~= nil, "the row says why it can't be skipped")
  w.noRoadAt = nil
  expect(w.till(function() return w.state() == "done" end, 400), "the road is found on the way, it arrives")
  clean(w, "after that")
end
do
  local w = aboard(world())
  local paid = 1000 - w.cash
  w.tick(60)
  w.use("Skip the ride or get out"); w.choose(nil, "timeout"); w.tick(1)
  expect(w.state() == "riding", "no answer changes nothing")
  w.use("Skip the ride or get out"); w.choose("no")
  expect(w.till(function() return w.state() == "off" end, 20) and not w.seatOf(ME), "out early")
  expect(w.cash > 1000 - paid and w.cash < 1000 - 10, "the rest of the way comes back, the base does not (" .. w.cash .. ")")
  clean(w, "out early")
  expect(#(w.store.rides or {}) == 0, "that is no ride to rate")
end
do
  local w = aboard(world())
  w.tick(20); w.out(ME)
  expect(w.till(function() return w.state() == "off" end, 5) and w.heard("You got out early"), "you jump out by yourself")
  clean(w, "jumped out")
end
-- ---------------------------------------------------------------------------------------------------- it does not even begin
local function refused(what, set, text)
  local w = world(); w.way = GOAL
  set(w)
  local it = w.item("app", "way", "Cab")
  local why = it.why
  if not why then it.on(0); w.tick(2) end
  expect(why == text or not why and w.heard(text) ~= nil, what .. ": " .. tostring(why or w.said[#w.said]))
  expect(w.cash == (w.poor or 1000) and not w.cab(), "  no cab, no money gone")
  clean(w, "  " .. what)
end
refused("no road", function(w) w.roads = false end, "No road near you, walk to a street first")
refused("spawning is off", function(w) w.spawns = false end, "Is SETTINGS > Labs > experimental spawning ON?")
refused("nobody to drive", function(w) w.noPeds = true end, "No driver could be placed")
refused("too poor", function(w) w.cash = 5; w.poor = 5 end, "Not enough in your wallet")
refused("stars", function(w) w.stars = 1 end, "Not while the police are after you")
refused("a mission", function(w) w.mission = true end, "Not in a mission")
refused("dead", function(w) w.e[ME].dead = true end, "Not now")
refused("next door", function(w) w.way = {x = 1050.0, y = 1005.0, z = 0.0} end, "You are nearly there")
do
  local w = world(); w.refuse = 1; order(w); w.tick(1)
  local _, c = w.cab()
  expect(c and c.model == 2, "a model the game refuses: the next one of its class")
  w.lacks = "TASK::SET_DRIVE_TASK_CRUISE_SPEED"
  expect(came(w), "a missing native that is only nice to have does not stop it")
end
-- ---------------------------------------------------------------------------------------------------- while it comes
local function ends(what, w, change, text, seconds, cash)
  change(w, w.cab())
  expect(w.till(function() return w.state() == "off" end, seconds or 10) and (not text or w.heard(text) ~= nil), what .. ": " .. tostring(w.said[#w.said]))
  w.tick(4)
  if cash then expect(w.cash == cash, "  money: " .. w.cash .. " of " .. cash) end
  clean(w, "  " .. what)
  return w
end
local function ordered() local w = world(); order(w); w.tick(2) return w end
local function waiting() local w = world(); order(w); assert(came(w)) return w end
do
  local w = world(); order(w); w.tick(2)
  w.jam = true
  local moved = w.moved or 0
  expect(w.till(function() return (w.moved or 0) > moved end, 60), "the cab is stuck: put nearer once")
  local _, c = w.cab()
  expect(w.dist(c, w.e[ME]) >= 44 and w.dist(c, w.e[ME]) <= 91, string.format("  it stands %.0f m away", w.dist(c, w.e[ME])))
  ends("stuck again", w, function() end, "No cab gets through to you", 120, 1000)
  local v = world(); order(v); v.tick(2); v.jam = true
  v.till(function() return (v.moved or 0) > 0 end, 60); v.jam = false
  expect(came(v), "nearer, and then it does come")
end
ends("called off", ordered(), function(w) w.press("app", "", "Call off the cab") end, "Called off", 2, 1000)
do                                               -- called off in the very moment the game makes the car
  local w = world()
  local make = w.vh.spawn_vehicle
  w.vh.spawn_vehicle = function(...) w.page_.actions["Call off the cab, or get out here"](); return make(...) end
  order(w); w.tick(3)
  expect(w.state() == "off" and not w.cab(), "called off while the game makes the car: it goes again")
  clean(w, "  that")
end
ends("stars while it comes", ordered(), function(w) w.stars = 2 end, "saw the police", 2, 1000)
ends("a mission while it comes", ordered(), function(w) w.mission = true end, "A mission begins", 2, 1000)
ends("the driver dies", ordered(), function(w, _, _, d) w.e[d].dead = true end, "Your driver is dead", 2, 1000)
ends("the cab is gone", ordered(), function(w, c) w.e[c] = nil; w.released[c] = false end, "Your cab is gone", 2, 1000)
ends("you die", ordered(), function(w) w.e[ME].dead = true; w.vh.emit("player_died", {}) end, nil, 2, 1000)
ends("a save is loaded", ordered(), function(w) w.vh.emit("player_spawned", {}) end, nil, 2, 1000)
ends("another character", ordered(), function(w) w.e[8] = {ped = true, x = 0.0, y = 0.0, z = 0.0}; w.released[8] = true; w.me = 8 end, nil, 2, 1000)
do                                               -- far away: once the cab is put nearer (2026-12-22), the second time the ride is over
  local w = ordered(); local moved = w.moved or 0; w.e[ME].x = 5000.0
  expect(w.till(function() return (w.moved or 0) > moved end, 5) and w.state() ~= "off", "far away: the cab is put nearer once")
  w.tick(2)
  ends("far away again", w, function(v) v.e[ME].x = -5000.0 end, "too far from your cab", 5, 1000)
end
do
  local w = ordered(); w.e[ME].x, w.e[ME].y = 1200.0, 1210.0
  expect(came(w) and w.dist(select(2, w.cab()), w.e[ME]) < 40, "you walk on: the cab comes to where you are now")
end
-- ---------------------------------------------------------------------------------------------------- at the kerb
ends("you walk away", waiting(), function(w) w.e[ME].x = w.e[ME].x + 100 end, "You walked away", 30, 1000)
ends("you do not get in", waiting(), function() end, "left without you", 130, 1000)
ends("a gun at the driver", waiting(), function(w, _, _, d) w.aim = d end, "You scared your driver", 2, 1000)
ends("shots beside the cab", waiting(), function(w) w.shooting = true end, "You scared your driver", 2, 1000)
do
  local w = ends("you steal the cab", waiting(), function(w, c, _, d) w.out(d); w.sit(ME, c, -1) end, "You took the cab", 3, 1000)
  expect(w.page("app", "way")[3].why == "You took a cab, nobody comes for a while", "  nobody comes after that")
  w.tick(601); expect(w.page("app", "way")[3].why == nil, "  for ten minutes")
  ends("you pull the driver out", waiting(), function(v, _, _, d) v.out(d); v.jacking = true end, "You took the cab", 3, 1000)
end
ends("the driver gets out", waiting(), function(w, _, _, d) w.out(d) end, "Your driver ran away", 4, 1000)
do
  local w = waiting(); w.doorStuck = true
  local _, c = w.cab(); w.e[ME].x, w.e[ME].y = c.x + 3, c.y
  w.use("Get in")
  expect(w.till(function() return w.state() == "riding" end, 12), "the door sticks: straight onto the seat")
  local v = waiting(); v.doorStuck = true; v.use("Get in"); v.e[ME].x = v.e[ME].x + 30; v.tick(13)
  expect(v.state() ~= "riding" and next(v.prompts), "but not from far away: the prompt comes back")
  local s = waiting(); local id = s.cab(); s.sit(ME, id, 1); s.tick(1)
  expect(s.state() == "riding", "the game's own key to get in does it too")
  local o = waiting(); o.own = 900; o.e[900] = {x = 1010.0, y = 1005.0, z = 5.0, h = 0.0, seats = {[-1] = ME}}; o.use("Get in")
  expect(o.heard("get out of your own car first") and next(o.prompts), "not from your own car")
  local t = waiting(); t.cash = 3; t.use("Get in"); expect(t.heard("in your wallet") and t.cash == 3, "the money went elsewhere meanwhile")
  local u = waiting(); u.noTake = true; u.use("Get in")
  expect(u.till(function() return u.state() == "off" end, 30) and u.heard("could not be paid") and u.cash == 1000 and not u.seatOf(ME), "a fare the game does not book: out again")
  clean(u, "  that")
end
-- ---------------------------------------------------------------------------------------------------- on the way
ends("stars on the way", aboard(world()), function(w) w.stars = 1 end, "no trouble with the police", 10)
ends("a mission on the way", aboard(world()), function(w) w.mission = true end, "A mission begins", 2)
ends("you shoot the driver", aboard(world()), function(w, _, _, d) w.e[d].dead, w.e[d].hurt = true, true end, "Your driver is dead", 2, 1000 - 35)
ends("somebody else shoots the driver", aboard(world()), function(w, _, _, d) w.e[d].dead = true end, "Your driver is dead", 2, 1000)
ends("a gun at the driver on the way", aboard(world()), function(w, _, _, d) w.aim = d end, "You scared your driver", 2, 1000 - 35)
ends("you die on the way", aboard(world()), function(w) w.e[ME].dead = true end, nil, 2, 1000 - 35)
do
  local w = aboard(world()); w.tick(10); w.jam = true
  local moved = w.moved or 0
  w.tick(60); expect((w.moved or 0) == moved and w.seatOf(ME), "a minute at a red light is not stuck")
  expect(w.till(function() return (w.moved or 0) > moved end, 60) and w.seatOf(ME), "stuck with you in it: once further on")
  ends("stuck again on the way", w, function() end, "Your money comes back", 150, 1000)
  local v = aboard(world()); v.wall = 40; v.till(function() return v.state() ~= "riding" end, 500)
  expect(v.state() == "done", "the road ends 40 m before the goal: that is there")
  clean(v, "  that")
  local u = aboard(world()); u.noAdd = true; u.jam = true
  u.till(function() return u.state() == "off" end, 300); u.tick(5)
  expect(u.store.owed_by.you == 35 and u.cash == 965, "a full wallet: the money is noted")
  u.noAdd = false; u.tick(12)
  expect(u.store.owed_by.you == 0 and u.cash == 1000, "and comes later")
  local x = world({owed = 40}); x.tick(12); expect(x.cash == 1040 and x.store.owed == 0, "also after a restart, from a store of 1.0.0")
  -- a store of 1.0.0 (one list for both, one sum, a driver of your own) played as Jason, then as Lucia
  local old = {rides = {{name = "The pier", x = 1, y = 2, who = "Otis"}}, good = {Otis = 3}, regular = "Otis", owed = 60}
  local j = world(old); j.model = "player_jason"; j.tick(12)
  expect(j.cash == 1060 and j.store.owed == 0, "1.0.0: what was owed goes to whoever is played, once ($" .. j.cash .. ")")
  expect(type(j.store.rides_jason) == "table" and j.store.rides_jason[1].name == "The pier" and j.store.regular_jason == "Otis" and (j.store.good_jason or {}).Otis == 3,
    "1.0.0: Jason, played first, has the rides, the drivers and the driver of his own")
  expect(j.store.rides[1].name == "The pier" and j.store.regular == "Otis", "1.0.0: the old lists stay for whoever goes back")
  j.model = "player_lucia"; j.tick(3)
  local rows = 0
  for _, it in ipairs(j.page("app", "")) do if type(it) == "table" and it.open and it.open:find("^to:") then rows = rows + 1 end end
  expect(rows == 0 and j.store.regular_lucia == nil, "1.0.0: Lucia starts with none of it, and takes nothing from Jason (" .. rows .. ")")
  j.model = "player_jason"; j.tick(3)
  rows = 0
  for _, it in ipairs(j.page("app", "")) do if type(it) == "table" and it.open and it.open:find("^to:") then rows = rows + 1 end end
  expect(rows == 1, "1.0.0: back as Jason the ride is there again (" .. rows .. ")")
  local l = world({owed = 40, owed_for = "lucia"}); l.model = "player_jason"; l.tick(25)
  expect(l.cash == 1000 and l.store.owed == 40, "a store of 1.1 before this change: what is noted for Lucia is not Jason's")
  l.model = "player_lucia"; l.tick(25); expect(l.cash == 1040 and l.store.owed == 0, "and reaches Lucia")
  local b = world({owed_by = {jason = 30, lucia = 50, you = "x"}}); b.model = "player_lucia"; b.tick(25)
  expect(b.cash == 1050 and b.store.owed_by.jason == 30 and b.store.owed_by.lucia == 0, "a sum for each: Lucia gets hers, Jason's waits ($" .. b.cash .. ")")
  b.model = "player_jason"; b.tick(25); expect(b.cash == 1080 and b.store.owed_by.jason == 0, "and Jason his")
  local y = aboard(world()); y.stay = true; y.press("app", "", "Get out here")
  expect(y.till(function() return y.state() == "off" end, 60), "you stay in your seat: the ride ends all the same")
  clean(y, "  that")
end
do
  local w = aboard(world())
  w.press("app", "", "Skip the ride"); w.tick(2)
  for _, fn in ipairs(w.stops) do fn() end
  w.timers = {}
  clean(w, "switched off in the dark of a skip")
  expect(w.cash > 965, "and the rest of the fare is back")
  local v = aboard(world()); v.press("app", "", "Skip the ride"); v.tick(2); v.e[ME].dead = true; v.vh.emit("player_died", {}); v.tick(12)
  clean(v, "you die in the dark of a skip")
end
-- ---------------------------------------------------------------------------------------------------- other mods
do
  local w = world()
  w.on[#w.on + 1] = {"places_ask", function() w.vh.emit("places", {from = "Homes", list = {{name = "My flat", x = 2000, y = 1000, z = 3}, {name = 5}, 7}}); w.vh.emit("places", {from = "Clinics", list = {{name = "Clinic", x = 1500, y = 0}}}) end}
  expect(w.page("app", "places")[1].text == "Looking around ...", "homes and clinics are asked for")
  w.tick(1)
  local p = w.page("app", "places")
  expect(p[1].text == "Homes" and p[2].text == "My flat" and w.page("app", p[2].open).title == "My flat", "homes come first, each with its page")
  w.page("app", "k:food"); w.tick(1)
  local q; for _, e in ipairs(w.sent) do if e[1] == "place_find" then q = e[2] end end
  expect(q["for"] == "rides:food" and q.kinds[1] == "food", "the nearest food is asked for")
  w.tick(4); expect(w.page("app", "k:food")[1].text == "Needs the part Map markers.", "nobody answers: it says what is missing")
  w.vh.emit("place_found", {["for"] = "rides:food", list = {{name = "Far", kind = "food", x = 9000, y = 0}, {name = "Near", kind = "food", x = 1300, y = 1000}, {name = "Bad", x = "b"}}}); w.tick(1)
  expect(w.page("app", "k:food")[1].text == "Near" and #w.page("app", "k:food") == 2, "the nearest first")
  w.vh.emit("ride_ask", {name = "the meeting", x = 2500, y = 1000, z = 3}); w.tick(1)
  expect(w.panel and w.panel.spec.text == "Order a cab for $29? To: the meeting" and not w.cab(), "another part orders one: you are asked first")
  w.choose("yes"); w.tick(1); expect(w.cab() ~= nil, "and it comes")
  w.vh.emit("ride_ask", {name = "x", x = 1, y = 1}); w.tick(1); expect(not w.panel, "a second one is not asked for")
  local v = world(); v.vh.emit("ride_ask", {name = "there", x = 2500, y = 1000}); v.tick(1); v.choose("no"); v.tick(1)
  expect(v.state() == "off" and not v.cab(), "no is no, and the other part hears it")
  for _, bad in ipairs({5, {}, {x = "a", y = 1}}) do v.vh.emit("ride_ask", bad); v.vh.emit("places", bad); v.vh.emit("place_found", bad); v.vh.emit("contact_call", bad) end
  v.tick(1); expect(#v.bad == 0 and not v.panel, "nonsense breaks nothing")
  v.vh.emit("contacts_ask", {}); v.tick(1)
  local function act(i) for j = #v.sent, 1, -1 do if v.sent[j][1] == "contacts" then return v.sent[j][2].list[1].acts[i] end end end
  expect(act(1).why == "Set one on the map first", "in Contacts, without a waypoint")
  v.way = GOAL; v.vh.emit("contacts_ask", {}); v.tick(1); expect(act(1).confirm and act(1).right == "$35", "with one: price and question")
  v.vh.emit("contact_call", {from = "rides", id = "cab", act = "way"}); v.tick(2); expect(v.cab() ~= nil, "a call brings a cab")
  v.vh.emit("contact_call", {from = "rides", id = "cab", act = "off"}); v.tick(1); expect(v.state() == "off", "and another one sends it away")
end
do                                               -- the test ride: nobody presses anything
  local w = world()
  w.vh.emit("ride_test", {}); w.tick(1)
  expect(w.cab() ~= nil and w.till(function() return w.state() == "done" end, 200), "the test ride goes through by itself")
  expect(w.cash == 1000 and #(w.store.rides or {}) == 0, "it is free and is not kept")
  clean(w, "the test ride")
end
do                                               -- what it costs
  local w = world(); w.natives = 0; w.tick(20)
  expect(w.natives <= 20, "no ride: one look a second at who is played (whose.lua), and no other game function (" .. w.natives .. " in 20 s)")
  aboard(w); w.natives = 0; w.tick(20)
  expect(w.natives / 20 < 120, string.format("a ride: %.0f game functions a second", w.natives / 20))
  w.units = "imperial"; expect(w.item("app", "way", "Cab") and w.page("app", "way")[1].right:find("mi"), "miles for those who have them")
end
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("rides_test failed") end
