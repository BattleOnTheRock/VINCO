-- Work and City careers together, outside the game (plain Lua 5.4 with a stand-in "vh"): thirty days of a steady job with real shifts, played step
-- by step; a load, a mission in the middle, two characters, a course that opens a career, a dismissal.
-- Run: runner.exe tests/careers_test.lua <mods-builtin/scripts>
local root = arg[1]
local failed, checks = 0, 0
local function expect(ok, what) checks = checks + 1 if not ok then failed = failed + 1 end print((ok and "ok    " or "FAIL  ") .. what) end
local function copy(v) if type(v) ~= "table" then return v end local o = {} for k, x in pairs(v) do o[copy(k)] = copy(x) end return o end
local MODS = {work = root .. "/better-life/parts/work/", ["city-careers"] = root .. "/city-careers/"}

local function game(saved)                        -- two mods on one line of events; you are where the marker is, and answer what PICK says
  local g = {now = 1000, day = 1, hour = 8, minute = 0, cash = 500, model = 0xC3, pos = {x = -1290.0, y = 600.0, z = 2.0}, saved = saved or {}, sent = {}, queue = {}, mods = {}, mission = false, panels = {}, most = {}, notes = {}}
  local function host(id, folder)
    local m = {id = id, on = {}, timers = {}, threads = {}, action = {}, status = {}, stop = {}}
    g.saved[id] = g.saved[id] or {}
    local store = g.saved[id]
    local N = {
      ["PLAYER::PLAYER_PED_ID"] = function() return 7 end, ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return 0 end, ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return e == 7 end,
      ["ENTITY::GET_ENTITY_COORDS"] = function() return {x = g.pos.x, y = g.pos.y, z = g.pos.z} end,
      ["CLOCK::GET_CLOCK_YEAR"] = function() return 2026 end, ["CLOCK::GET_CLOCK_MONTH"] = function() return 4 end, ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return g.day end,
      ["CLOCK::GET_CLOCK_HOURS"] = function() return g.hour end, ["CLOCK::GET_CLOCK_MINUTES"] = function() return g.minute end, ["PED::IS_PED_USING_SCENARIO_HASH"] = function() return true end,
    }
    local vh
    vh = {
      native = function(name, ...) if N[name] then return N[name](...) end return nil end, ticks = function() return g.now end, paused = function() return false end, log = function(t) g.notes[#g.notes + 1] = t end, notify = function(t) g.notes[#g.notes + 1] = t end,
      note = function(v) g.notes[#g.notes + 1] = type(v) == "table" and v.text or v return true end, has = function(n) return n ~= "screen" and n ~= "street" end, mission = function() return g.mission end, units = function() return "metric" end,
      joaat = function(t) return #t end, model_key = function() return g.model end, model_name = function() return g.model == 0xC3 and "player_jason" or "player_lucia" end, find_model = function() return nil end, world_to_screen = function() return nil end, nearby_people = function() return {} end, nearby_vehicles = function() return {} end,
      road_near = function(p) return {x = p.x, y = p.y, z = p.z}, 0.0 end, marker_add = function() return 1 end, marker_remove = function() end, marker_colour = function() end, marker_name = function() end, task_line = function() end,
      cash = function() return g.cash end, cash_add = function(a) assert(math.type(a) == "integer" and a >= 1 and a <= 5000, "whole dollars, at most 5,000: " .. tostring(a)) if g.cash + a > 20000 then return false, "the wallet is full" end g.cash = g.cash + a return true end,
      cash_take = function(a) assert(math.type(a) == "integer" and a >= 1) if a > g.cash then return false, "not enough" end g.cash = g.cash - a return true end, bank_take = function() return false, "no" end, bank_add = function() return false, "no" end,
      store = {get = function(k, d) if store[k] == nil then return copy(d) end return store[k] end, set = function(k, v) store[k] = copy(v) end, delete = function(k) store[k] = nil end},
      read_file = function(name) local f = io.open(folder .. name, "rb") if not f then return nil end local t = f:read("a") f:close() return t end,
      on = function(e, fn) m.on[e] = m.on[e] or {} table.insert(m.on[e], fn) end, emit = function(e, v) g.queue[#g.queue + 1] = {e, copy(v), id} end, on_stop = function(fn) table.insert(m.stop, fn) end, on_frame = function() end,
      every = function(ms, fn) local t = {fn = fn, every = ms, at = g.now + ms} m.timers[#m.timers + 1] = t return t end, cancel = function(t) local was = t and not t.off if t then t.off = true end return was end, after = function(ms, fn) m.threads[#m.threads + 1] = {co = coroutine.create(fn), at = g.now + ms} end, wait = function(ms) coroutine.yield(ms or 0) end,
    }
    local function panel(kind) return function(o) assert(#(o.text or "") <= 260, "too long: " .. tostring(o.text)) local p = {kind = kind, o = o, id = #g.most + 1, mod = m} g.most[p.id] = p g.panels[#g.panels + 1] = p return p.id end end
    vh.talk, vh.call, vh.decide, vh.prompt = panel("talk"), panel("call"), panel("decide"), panel("prompt")
    vh.note_close = function(i) for k, p in ipairs(g.panels) do if p.id == i then table.remove(g.panels, k) return end end end
    vh.page = function()
      local p = {}
      for _, k in ipairs({"section", "help", "info", "choice"}) do p[k] = function() end end
      p.action = function(_, l, fn) m.action[l] = fn end p.status = function(_, l, fn) m.status[l] = fn end
      p.settings = function(_, list) local c = {} for _, s in ipairs(list) do if s.id then c[s.id] = s.default end end c.vehicle, c.people, c.scene = false, false, false m.cfg = c return c end
      return p
    end
    m.env = setmetatable({vh = vh}, {__index = _G})
    m.env.load = function(text, name) return load(text, name, "t", m.env) end
    assert(load(vh.read_file("main.lua"), "=" .. id, "t", m.env))()
    g.mods[id] = m
  end
  host("work", MODS.work) host("city-careers", MODS["city-careers"])
  local function tick()
    g.now = g.now + 50
    local q = g.queue g.queue = {}
    for _, e in ipairs(q) do g.sent[#g.sent + 1] = e for _, m in pairs(g.mods) do for _, fn in ipairs(m.on[e[1]] or {}) do fn(e[1], copy(e[2])) end end end
    for _, m in pairs(g.mods) do
      for _, t in ipairs(m.timers) do if not t.off and g.now >= t.at then t.at = g.now + t.every t.fn() end end
      local list = m.threads m.threads = {}
      for _, t in ipairs(list) do
        if g.now >= t.at then local ok, ms = coroutine.resume(t.co) assert(ok, tostring(ms)) if coroutine.status(t.co) ~= "dead" then t.at = g.now + ms m.threads[#m.threads + 1] = t end else m.threads[#m.threads + 1] = t end
      end
    end
  end
  function g.run(ms) for _ = 1, ms // 50 do tick() end end
  function g.count(e, from) local c, last = 0, nil for i = from or 1, #g.sent do if g.sent[i][1] == e then c = c + 1 last = g.sent[i][2] end end return c, last end
  function g.up(name) for i = 1, 60 do local f = g.mods.work.on.job_ask[1] local n, v = debug.getupvalue(f, i) if n == name then return v end end end
  function g.my(id) local s = g.saved[id]["who_" .. string.format("%X", g.model)] return s or {} end
  function g.pick(p)                              -- the best answer: from the tables of the mod itself
    local list = p.o.options or {}
    if p.kind == "call" then return "yes" end
    if #list == 0 then return nil end
    if g.want then for _, o in ipairs(list) do if type(o) == "table" and g.want(o.text) then return o.id end end end
    for _, s in ipairs(g.good) do if s.text == p.o.text then local top for i, o in ipairs(s.options) do if not top or o[2] > s.options[top][2] then top = i end end return tostring(top) end end
    for _, id in ipairs({"right", "sign", "yes", "no", "2", "true", "give"}) do for _, o in ipairs(list) do if type(o) == "table" and o.id == id then return id end end end
    return type(list[1]) == "table" and list[1].id or "1"
  end
  g.good = {}
  for _, k in pairs(assert(loadfile(MODS["city-careers"] .. "careers.lua"))()) do for _, l in ipairs({k.scenes, k.choices}) do for _, s in ipairs(l) do g.good[#g.good + 1] = s end end end
  -- One look at what is asked; who works stands where the prompt is.
  function g.act()
    local e for i = #g.sent, 1, -1 do if g.sent[i][1] == "guide_to" then e = g.sent[i][2] break elseif g.sent[i][1] == "guide_off" then break end end
    if e then g.pos = {x = e.x, y = e.y, z = e.z} end
    local p = table.remove(g.panels)
    if p and p.kind == "prompt" then
      g.panels[#g.panels + 1] = p
      if p.o.text ~= "Job centre" then g.pos = {x = p.o.at.x, y = p.o.at.y, z = p.o.at.z} p.o.on_use() end
    elseif p then local id = g.pick(p) p.o.on_answer(id, id == nil and "read" or nil) end
    g.run(200)
  end
  -- The same at the pace of a person: 40 km/h beyond 120 m, else at a run; a key a second after it is there, an answer when it has been read.
  local seen, at
  function g.slowly()
    local e for i = #g.sent, 1, -1 do if g.sent[i][1] == "guide_to" then e = g.sent[i][2] break elseif g.sent[i][1] == "guide_off" then break end end
    local p = g.panels[#g.panels]
    if p and p.kind == "prompt" and p.o.text ~= "Job centre" then e = e or p.o.at end
    if p ~= seen then seen, at = p, g.now end
    if e and (not p or p.kind == "prompt") then
      local dx, dy = e.x - g.pos.x, e.y - g.pos.y
      local d = math.sqrt(dx * dx + dy * dy)
      local go = math.min(d, (d > 120 and 11 or 3.5) * 0.2)
      if d > 1 then g.pos = {x = g.pos.x + dx / d * go, y = g.pos.y + dy / d * go, z = e.z} end
      if d < 3 and p and p.kind == "prompt" and g.now - at > 1000 then seen = nil p.o.on_use() end
    elseif p and p.kind ~= "prompt" and g.now - at > 1500 + #(p.o.text or "") * 45 + #(p.o.options or {}) * 700 then
      table.remove(g.panels) seen = nil
      local id = g.pick(p) p.o.on_answer(id, id == nil and "read" or nil)
    end
    g.run(200)
  end
  function g.busy() return not g.mods["city-careers"].status["Doing now"]():find("^nothing") end
  function g.close() for _, m in pairs(g.mods) do for _, fn in ipairs(m.stop) do fn() end end return copy(g.saved) end
  g.run(2500)
  return g
end
local function steadyOf(g) return g.my("work").steady end
local function press(g, id, act) g.queue[#g.queue + 1] = {"web_do", {from = "work", id = "jobs", act = act}, "phone"} g.run(200) end
local function until_(g, cond, most) for _ = 1, most or 8000 do if cond() then return true end g.act() end return false end
local function ask(g) g.queue[#g.queue + 1] = {"job_ask", {}, "phone"} g.run(300) end
local function hire(g, id) ask(g) press(g, "work", "apply:" .. id) for _ = 1, 60 do g.act() if steadyOf(g) then return true end end return steadyOf(g) ~= nil end
local function shift(g, id) ask(g) g.queue[#g.queue + 1] = {"job_take", {from = "city-careers", id = id}, "phone"} g.run(1500) return g.busy() end
math.randomseed(12)

-- ---------------------------------------------------------------- thirty days
local g = game()
expect(hire(g, "postal"), "hired as a postal worker by the phone's Job board")
expect(g.count("job_change") == 1 and select(2, g.count("job")).who == "jason", "the others hear of it, with the name of the character")
local shifts, order = 0, {}
local mark = 1
for day = 2, 30 do
  g.day, g.hour = day, 8
  g.run(2500)
  local j = steadyOf(g)
  if not j then break end
  if day == 11 then                               -- a load: both mods start again with what the save has
    local saved, was = g.close(), j
    local sent, cash, model = g.sent, g.cash, g.model
    g = game(saved)
    g.day, g.hour, g.sent, g.cash = day, 8, sent, cash
    g.run(2500)
    j = steadyOf(g)
    expect(j and j.id == "postal" and j.done == was.done and j.day == was.day, "day 11, a load: the same job, " .. j.done .. " shifts")
  end
  local today = g.mods.work.status["Next shift"]()
  if day <= 17 and today:find("^today") then
    local before = j.done
    expect(shift(g, "postal"), "day " .. day .. ": the shift begins")
    if shifts == 2 then                           -- a mission in the middle
      for _ = 1, 25 do g.act() end
      g.mission = true g.run(6000)
      expect(not g.busy() or g.mods["city-careers"].status["Doing now"]():find("interrupted"), "a mission takes you away, the shift waits")
      g.mission = false g.run(9000)
    end
    expect(until_(g, function() return not g.busy() end), "and ends")
    g.run(500)
    j = steadyOf(g)
    if j and j.done == before + 1 then shifts = shifts + 1 end
  end
  for i = mark, #g.sent do if g.sent[i][1] == "job_change" then order[#order + 1] = g.sent[i][2].what end end
  mark = #g.sent + 1
end
for i = mark, #g.sent do if g.sent[i][1] == "job_change" then order[#order + 1] = g.sent[i][2].what end end
local text = table.concat(order, " ")
print("      " .. text)
expect(shifts >= 6 and shifts <= 9, shifts .. " whole shifts in 16 days counted for the job")
expect(text:find("trial_over.*missed.*missed.*warned.*sacked") ~= nil, "trial over, then missed, warned, sacked")
expect(steadyOf(g) == nil and g.my("work").refs[1].how == "sacked", "the job is lost, with a reference that says so")
expect(g.my("city-careers").career.postal.done == shifts, "City careers counts the same shifts: " .. g.my("city-careers").career.postal.done)
expect(g.cash > 5000, "the wages are in the wallet: $" .. g.cash)

-- ---------------------------------------------------------------- a course opens a career
g.day, g.hour = 1, 9 g = game() ask(g) ask(g)
expect(g.mods["city-careers"].status["Security guard: where you stand"]() == "First the course as a guard", "a guard needs the course, when Work is there to teach it")
press(g, "work", "course:guard") local n for _ = 1, 6000 do g.act() n = g.count("course_done") if n > 0 then break end end
expect(n == 1, "the course, played to the end") g.run(11000)
expect(g.mods["city-careers"].status["Security guard: where you stand"]():find("1 of 5") ~= nil, "now the door is open: " .. g.mods["city-careers"].status["Security guard: where you stand"]())
g.want = nil expect(hire(g, "guard"), "and Bayline Security takes you") g.run(11000) expect(select(2, g.count("job")).guard == true and select(2, g.count("work")).contracts.guard == true, "a guard for the gun permit")

-- ---------------------------------------------------------------- a decision that comes back
g = game() hire(g, "postal") g.my("city-careers") g.want = function(t) return t == "Keep the money" end
local real = math.random math.random = function(a, b) if a == 100 and not b then return 1 end if a then return b and real(a, b) or real(a) end return real() end
g.day = 2 g.run(2500) shift(g, "postal") until_(g, function() return not g.busy() end) g.day = 4 g.run(2500) shift(g, "postal") until_(g, function() return not g.busy() end) math.random = real g.run(500)
local c, v = g.count("job_trouble") expect(c == 1 and v.what == "money missing from a letter" and steadyOf(g) and steadyOf(g).warned == 1, "money out of an envelope: a warning at the next shift, from " .. (steadyOf(g) and "Marlene Pike" or "nobody"))

-- ---------------------------------------------------------------- two characters
g = game() hire(g, "refuse") g.model = 0xC4 g.queue[#g.queue + 1] = {"player_spawned", {}, "menu"} g.run(12000)
expect(steadyOf(g) == nil and select(2, g.count("job")).has == false and select(2, g.count("job")).who == "lucia", "she has no job, he has") expect(hire(g, "taxi") == false, "no cabs without the mod") expect(hire(g, "server"), "she finds one of her own")
g.model = 0xC3 g.queue[#g.queue + 1] = {"player_spawned", {}, "menu"} g.run(2500) expect(steadyOf(g).id == "refuse", "his is untouched")

-- ---------------------------------------------------------------- how long it all takes
g = game() g.cash = 5000
for _, id in ipairs({"forklift", "first-aid", "guard", "lorry", "catering"}) do
  local from, done = g.now, g.count("course_done")
  press(g, "work", "course:" .. id) for _ = 1, 9000 do g.slowly() if g.count("course_done") > done then break end end
  local min = (g.now - from) / 60000
  expect(g.count("course_done") > done and min >= 7 and min <= 14, string.format("%s: about ten minutes, %.1f", id, min))
end
g.run(11000)
for _, id in ipairs({"postal", "server", "guard", "refuse", "lorry"}) do
  g.cash = 0 shift(g, id) local from = g.now for _ = 1, 12000 do g.slowly() if not g.busy() then break end end
  local min = (g.now - from) / 60000
  expect(not g.busy() and min >= 15 and min <= 26, string.format("a shift, %s: about twenty minutes, %.1f", id, min)) g.run(500)
end

print(string.format("careers_test: %d checks, %d failed", checks, failed))
os.exit(failed == 0)
