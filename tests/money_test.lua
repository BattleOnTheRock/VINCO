-- The money of all Lua mods together, outside the game (plain Lua 5.4). It loads the real files of the mods against a small stand-in
-- for "vh", takes their own tables and pay functions out of them, and works out
--   1. what an hour of each job brings, in each rank and each setting of Economy's money balance
--   2. what a careful, an average and a greedy player own after 60 days of the game
--   3. what each way to make money without work brings (shops, firms, rent, trading, sleeping on and on)
--   4. how many hours of work a home and a car are
-- and fails when one of them leaves the band that is written down here.
-- Run: lua tests/money_test.lua <folder of the scripts> [-v]
local ROOT = arg[1]
local LOUD = arg[2] == "-v"
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  if LOUD or not ok then print((ok and "ok    " or "FAIL  ") .. what) end
  return ok
end
local function near(a, b, share, what) return expect(math.abs(a - b) <= math.abs(b) * share + 1e-6, string.format("%s: %.2f, wanted %.2f", what, a, b)) end
local function money(v) local s = tostring(math.floor(v + 0.5)):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", ""):gsub("^%-,", "-") return "$" .. s end
math.randomseed(20261224)

-- ---------------------------------------------------------------------------------------------------- the stand-in and the loader
local function slurp(path) local f = io.open(path, "rb"); if not f then return nil end local t = f:read("a"); f:close(); return t end
local function exists(path) local f = io.open(path, "rb"); if f then f:close() end return f ~= nil end
expect(exists(ROOT .. "/taxi/main.lua") and exists(ROOT .. "/better-life/parts/economy/main.lua"), "the folder of the scripts is there")
if failed > 0 then os.exit(1) end

local Page = {}
Page.__index = function() return function() return 1 end end
local function host(folder, settings)
  local g = {store = {}, events = {}, sent = {}, now = 1000, day = 3, hour = 12, minute = 0, cash = 5000, bank = 100000, folder = folder}
  local vh = {}
  g.vh = vh
  vh.log, vh.notify = function() end, function() end
  vh.ticks = function() return g.now end
  vh.read_file = function(name) return slurp(folder .. "/" .. name) end
  vh.store = {get = function(k, d) local v = g.store[k]; if v == nil then return d end return v end, set = function(k, v) g.store[k] = v end, delete = function(k) g.store[k] = nil end,
              keys = function() return {} end, clear = function() g.store = {} end}
  vh.on = function(name, fn) g.events[name] = g.events[name] or {}; table.insert(g.events[name], fn); return 1 end
  vh.emit = function(name, v) g.sent[#g.sent + 1] = {name, v}; for _, fn in ipairs(g.events[name] or {}) do fn(name, v) end return true end
  vh.every, vh.after, vh.hotkey = function() return 1 end, function() return 1 end, function() return 1 end
  vh.on_frame, vh.on_stop, vh.wait, vh.cancel = function() end, function() end, function() end, function() end
  vh.cash, vh.bank = function() return g.cash end, function() return g.bank end
  vh.cash_add = function(s) g.cash = g.cash + s return true end
  vh.cash_take = function(s) if g.cash < s then return false, "not enough" end g.cash = g.cash - s return true end
  vh.bank_add = function(s) g.bank = g.bank + s return true end
  vh.bank_take = function(s) if g.bank < s then return false, "not enough" end g.bank = g.bank - s return true end
  vh.units = function() return "metric" end
  vh.mission, vh.paused = function() return false end, function() return false end
  vh.model_key, vh.find_model = function() return 0x1234 end, function() return 0x1234 end
  vh.model_name = function() return "Car (car)" end
  vh.native = function(name)
    if name == "PLAYER::PLAYER_PED_ID" then return 7 end
    if name:find("COORDS") then return {x = 0.0, y = 0.0, z = 0.0} end
    if name == "CLOCK::GET_CLOCK_HOURS" then return g.hour end
    if name == "CLOCK::GET_CLOCK_MINUTES" then return g.minute end
    if name == "CLOCK::GET_CLOCK_DAY_OF_MONTH" then return g.day end
    if name:find("::IS_") or name:find("::DOES_") or name:find("::HAS_") then return false end
    return 0
  end
  vh.mod = {folder = folder, name = "test", version = "1.0.0", author = "test"}
  vh.version = function() return "1.0.0" end
  vh.has = function(path) local t = vh for part in path:gmatch("[^.]+") do t = type(t) == "table" and rawget(t, part) or nil end return t ~= nil end
  vh.page = function()
    local p = setmetatable({}, Page)
    rawset(p, "settings", function(_, list)
      local out = {}
      for _, e in ipairs(list) do out[e.id] = e.default end
      for k, v in pairs(settings or {}) do out[k] = v end
      g.cfg = out
      return out
    end)
    return p
  end
  setmetatable(vh, {__index = function(_, name) if name == "better" then return nil end return function() return nil end end})
  return g
end
-- Runs a mod's main.lua and answers what EXPORT (a list of names) means at its end. The text is the real one; only one line is added.
local function run(id, export, settings)
  local folder = ROOT .. "/" .. (exists(ROOT .. "/" .. id .. "/main.lua") and id or "better-life/parts/" .. id)
  local g = host(folder, settings)
  local text = assert(slurp(folder .. "/main.lua"), id)
  local fields = {}
  for _, name in ipairs(export) do fields[#fields + 1] = name .. " = " .. name end
  g.out = {}
  local env = setmetatable({vh = g.vh, EXPORT = function(t) g.out = t end, print = function() end}, {__index = _G})
  local chunk = assert(load(text .. "\nEXPORT{" .. table.concat(fields, ", ") .. "}", "=" .. id, "t", env))
  chunk()
  g.folder, g.text = folder, text
  return g, g.out
end
-- The same for a second file, which answers a function: it is called by the test itself, so locals of it are taken by name.
local function upvalue(fn, name)
  for i = 1, 200 do local k, v = debug.getupvalue(fn, i); if not k then return nil end if k == name then return v end end
end
local function has(text, what, id) return expect(text:find(what, 1, true) ~= nil, id .. " still reckons with: " .. what) end

-- ---------------------------------------------------------------------------------------------------- what an hour of a job brings
-- The time a job takes is a model, the money is the mods' own. ASSUMED, until the log of a game run says better ("economy: <job>: n
-- jobs, n dollars in n minutes, n an hour"): 12.5 m/s from door to door in town, 9 with a bus or a tow truck, 30 to 38 in the air,
-- 11 on the water; a night lasts 24 of the 123 minutes of a day; you do it well, not perfectly.
local TOWN, NIGHT = 12.5, 24 / 123
local function mean(list, f) local s = 0 for _, x in ipairs(list) do s = s + f(x) end return s / #list end
local function nights(rank, from, by) return rank >= from and 1 + NIGHT * (by - 1) or 1 end
local JOBS, HAND = {}, {}                        -- id -> function(rank): dollars an hour "as before"; what the test had to type in

do                                                -- Taxi fares: the fare of depart(), the tip of pay()
  local g, x = run("taxi", {"MOODS", "GUESTS", "REACH", "cfg"})
  has(g.text, "(50 + d / 20) * (mood.pay or 1) * bonus * by * cfg.pay / 100", "taxi")
  has(g.text, "local bonus = 1 + 0.05 * (rank() - 1) + (goodCar(car) and 0.1 or 0)", "taxi")
  has(g.text, "(ride.second and 1.3 or 1) * (rank() >= 3 and J.night() and 1.5 or 1) * (cfg.count and (average() or 0) >= 4.5 and 1.15 or 1)", "taxi")
  JOBS.taxi = function(r)
    local reach = x.REACH[x.cfg.reach]
    local d = (reach[2] + reach[3]) / 2
    local sum = 0
    local function one(m, share)
      local pay = (50 + d / 20) * (m.pay or 1) * (1 + 0.05 * (r - 1) + 0.05) * (r >= 2 and 1 + 0.3 * x.cfg.pairs / 100 or 1) * nights(r, 3, 1.5) * (r >= 2 and 1.08 or 1)
      sum = sum + share * pay * (1 + 0.6 * (m.tip + 0.1)) * (m.runs and 0.8 or 1)      -- six in ten are quick enough for the tip
    end
    local s = x.cfg.guests / 100
    for _, m in ipairs(x.MOODS) do one(m, (1 - s) / #x.MOODS) end
    for _, m in ipairs(x.GUESTS) do one(m, s / #x.GUESTS) end
    return sum * 3600 / (x.cfg.pause + 25 + 15 + d / TOWN + 10)
  end
end
do                                                -- Courier jobs: start(), loaded(), deliver()
  local g, x = run("courier", {"KINDS", "GOODS", "ORDER", "SIZES", "cfg"})
  has(g.text, "math.min(2000, 100 + d / 10) * k.pay * bonus() * cfg.pay / 100", "courier")
  has(g.text, "(job.pay + far / 10) * g.pay * (1 + 0.25 * (size.rank - 1))", "courier")
  has(g.text, "job.pay = math.min(5000, math.floor(job.pay * 1.4))", "courier")
  JOBS.courier = function(r)
    local far, d, best = 800, 400 + (math.min(3, x.cfg.far) * 1000 - 400) / 2, 0
    for _, k in ipairs(x.KINDS) do                -- the kind you choose: the best of those without police
      if not k.hot then
        local size = 1 + 0.25 * (r >= 3 and 0.5 or r == 2 and 0.33 or 0)
        local pay = (100 + d / 10) * k.pay * 1.35 + far / 10
        pay = pay * mean(x.ORDER, function(o) return x.GOODS[o].pay end) * size * 1.2 * 1.05 * 1.1      -- the right vehicle every second time; the tip
        best = math.max(best, pay * (k.time < 1 and 0.75 or 0.95) * 3600 / (20 + far / TOWN + 20 + d / TOWN + 25))      -- one in four of the hurried ones comes too late
      end
    end
    return best
  end
end
do                                                -- City jobs: finish()
  local g, x = run("city-jobs", {"cfg"})
  for _, t in ipairs({"people = {}, pay = 250 + d / 3}", "pay = 300 + d / 3", "pay = 500 + d / 3", "call.pay + 25 + #call.riders * (10 + call.d / 40)", "math.min(2000, pay * (bonus and 1.5 or 1)) * (night and 1.5 or 1)"}) do has(g.text, t, "city-jobs") end
  JOBS["city-jobs"] = function(r)
    local d, extra = 425, 1.25 * nights(r, 2, 1.5)      -- the right vehicle every second time
    local fire = (250 + d / 3) / (x.cfg.pause + d / 10 + 75)
    local hurt = (250 + d / 3) / (x.cfg.pause + d / 10 + 95)
    local car = (300 + d / 3) / (x.cfg.pause + d / 10 + 150)
    local big = (500 + d / 3) / (x.cfg.pause + d / 10 + 200)
    local bus = (x.cfg.stops * (25 + 2 * (10 + 500 / 40)) * 1.25) / (x.cfg.pause + x.cfg.stops * (500 / 9 + 20))
    local list = {fire, hurt, car, bus}
    if r >= 3 then list[5] = big end
    return mean(list, function(v) return v end) * extra * 3600
  end
end
do                                                -- City careers: payOf(), a shift of twenty minutes, on average the five careers
  local _, x = run("city-careers", {"BASE", "K", "ORDER"})
  JOBS["city-careers"] = function(r) return mean(x.ORDER, function(id) return x.BASE[r] * x.K[id].by end) * 3 end
end
do                                                -- Police duty: pay(), the calm calls, the shift
  local g, x = run("police-duty", {"UNARMED", "ARMED", "CHASE", "RANKS", "cfg", "U"})
  has(g.text, "1 + 0.1 * (rank() - 1)", "police-duty")
  JOBS["police-duty"] = function(r)
    local rank = 1 + (r - 1) * (#x.RANKS - 1) / 4
    local foot, armed, chase = mean(x.UNARMED, function(k) return k.pay end), mean(x.ARMED, function(k) return k.pay end), mean(x.CHASE, function(k) return k.pay end)
    local calm = mean(x.U.KINDS, function(k) return k.pay end)
    local one = foot * 0.3 + armed * 0.15 + chase * 0.2 + calm * 0.35
    local minutes = x.cfg.every + 1.9             -- the break between two calls, the way there and the arrest
    return (one * 0.85 * 60 / minutes + 40 * 60) * (1 + 0.1 * (rank - 1))      -- one in seven gets away; $40 a minute of the shift
  end
end
do                                                -- Air service and Harbour jobs: their own payFor()
  local g, x = run("air-service", {"payFor", "BY", "J"})
  JOBS["air-service"] = function(r)
    x.J.rank, x.J.night = function() return r end, function() return false end
    local size = r >= 4 and 3 or r >= 2 and 2 or 1
    local function one(k, way, legs, speed, more) return x.payFor(k, way, size) * 0.96 * (more or 1) / (60 + way / speed + 35 * legs) end
    local sum = (one("sights", 6000, 4, 34) + one("freight", 8000, 2, 38) + one("search", 4500, 2, 30)) / 3 * nights(r, 3, 1.5)
    return sum * 3600
  end
  local h, y = run("harbour", {"payFor", "weight", "J"})
  JOBS.harbour = function(r)
    y.J.rank, y.J.night = function() return r end, function() return false end
    local by = y.weight(r >= 4, "goods")
    local goods = y.payFor("goods", 2600, by) * 0.95 * nights(r, 3, 1.5) / (30 + 2600 / 11 + 40)
    local ferry = y.payFor("ferry", 2200, by) * 0.95 / (30 + 60 + 2200 / 11 + 20)
    local fish = (y.payFor("fishing", 0, by) * 0.95 + 24 * 5 * by) / (3000 / 11 + 3 * 40)
    return (goods + ferry + fish) / 3 * 3600
  end
end
do                                                -- Train driver: rate() of a good stop, S.wage on the sum
  local g, x = run("train-driver", {"timetable"})
  local stop = x.timetable.rate(10, 8, 2, false, false)
  local plain = x.timetable.rate(40, 20, 3, false, false)
  JOBS["train-driver"] = function() return (stop + plain) / 2 * 60 / 1.6 end      -- a station every 1.6 minutes
end
do                                                -- Work: the small jobs
  local g, x = run("work", {"small", "cfg"})
  JOBS.work = function(r)
    local open = {}
    for _, k in ipairs(x.small.KINDS) do if k.rank <= r then open[#open + 1] = k end end
    return mean(open, function(k)
      local large = r >= 4 and k.id ~= "escort"
      return k.pay * (large and 1.6 or 1) * 0.95 / ((large and k.minutes * 1.5 or k.minutes) * 0.75 + 0.5) * 60 end)
  end
end

-- ---------------------------------------------------------------------------------------------------- the balance
local NAMES = {"As before", "Balanced", "Strict"}
local ORDER = {"taxi", "courier", "city-jobs", "police-duty", "air-service", "harbour", "train-driver", "work", "city-careers"}
local ECON = {}                                   -- balance -> {g, M, pays(rank)}
for b = 1, 3 do
  local g, x = run("economy", {"M", "LIFE", "cfg"}, {balance = b})
  ECON[b] = {M = x.M, LIFE = x.LIFE, cfg = x.cfg, pays = function(r)
    local ranks = {}
    for _, id in ipairs(ORDER) do ranks[id] = r end
    for _, fn in ipairs(g.events.work or {}) do fn("work", {ranks = ranks}) end
    return x.M.pays()
  end}
end
local START, TOP, BAND = 4000, 11000, 0.25        -- agreed: dollars an hour of ordinary work at first and in the highest rank, and how far a job may be off
expect(ECON[2].M.START == START and ECON[2].M.TOP == TOP, "Economy aims at $4,000 to $11,000 an hour")
expect(ECON[1].pays(1) == nil and ECON[1].M.mode().pay == 1 and ECON[1].M.mode().cost == 1 and ECON[1].M.mode().shops == 1, "as before: nothing is weighed")
local function hourly(b, id, r) local p = ECON[b].pays(r) return JOBS[id](r) * (p and (p[id] or ECON[b].M.mode().pay) or 1) end
-- As before: the sums are the ones from before Economy weighed anything. In the first rank there are no extras of a rank yet, so these are the old rules alone.
for id, sum in pairs({taxi = 4012, courier = 12671, ["city-jobs"] = 9862, ["police-duty"] = 9017, ["air-service"] = 2523, harbour = 2144, ["train-driver"] = 3094, work = 4153}) do
  near(hourly(1, id, 1), sum, 0.01, "As before, " .. id .. ": what it always brought")
end
for b = 2, 3 do
  local wage = ECON[b].M.mode().wage
  for r = 1, 5 do
    local aim = (START + (TOP - START) * (r - 1) / 4) * wage
    for _, id in ipairs(ORDER) do near(hourly(b, id, r), aim, BAND, string.format("%s, %s, rank %d: dollars an hour", NAMES[b], id, r)) end
  end
end
local BEST = {0, 0, 0}                            -- the best job in the highest rank
for b = 1, 3 do for _, id in ipairs(ORDER) do BEST[b] = math.max(BEST[b], hourly(b, id, 5)) end end

-- ---------------------------------------------------------------------------------------------------- ways to money that are no job
-- Each: how much in the best case a day of the game can bring, how much play that day wants at the least, and what an hour is then.
-- Days are lived, not slept: every one of these waits for 40 or 75 minutes of play. That is what makes a night in bed worth nothing.
local WAYS, DAY = {}, 123 / 60
local function lived(id, file, seconds)          -- the mod still wants that much play for a new day
  local text = slurp(ROOT .. "/" .. file) or ""
  local n = tonumber(text:match("LIVED = [%d, ]*(%d%d%d%d)")) or tonumber(text:match("REST = (%d+)")) or 0
  return expect(n >= seconds, id .. " wants " .. seconds // 60 .. " minutes of play for a new day (has " .. n // 60 .. ")")
end
-- BUSY: how long you are really at it (assumed); HOURS: how long you have to play until it can come again.
local function way(id, name, sum, hours, busy, note) WAYS[#WAYS + 1] = {id = id, name = name, sum = sum, hours = hours, busy = busy, note = note} end
do                                                -- three grown shops of the best kind, with managers, against what they cost
  local g, x = run("business", {"KINDS", "SHARED", "shared", "growPrice", "LEVELS", "GROW", "cfg"})
  for b = 1, 3 do
    local times, best = ECON[b].M.mode().shops, nil
    for _, k in ipairs(x.KINDS) do
      local s = {kind = k.id, level = x.LEVELS, times = times > 1 and times or nil}
      local open = (k.to - k.from) % 24
      local hour = k.hour * (1 + 0.4 * x.LEVELS) * times * x.cfg.pay / 100
      local all = 3 * hour * (times > 1 and x.shared(3 * hour) or 1)
      local goods = 3 * k.stock * (1 + 0.25 * x.LEVELS) * times / k.lasts
      local net = (all * 0.85 - goods) * open
      local price = 3 * k.price * times * (1 + x.GROW * 3) + 3 * 3700
      if not best or net > best.net then best = {net = net, price = price, name = k.name} end
    end
    WAYS.shops = WAYS.shops or {}
    WAYS.shops[b] = best
    expect(best.net / DAY <= BEST[b] * 1.05, string.format("%s: three grown shops (%s) bring %s an hour of the clock, less than the best job (%s)", NAMES[b], best.name, money(best.net / DAY), money(BEST[b])))
    expect(best.price / best.net >= 5 and best.price / best.net <= 60, string.format("%s: they pay for themselves in %.0f days", NAMES[b], best.price / best.net))
  end
  expect(g.text:find("stats.awake", 1, true) ~= nil, "a shop counts hours slept only up to the hours you were awake")
end
do                                                -- the firms: five with drivers, and the one of Work with helpers
  for _, f in ipairs({{"taxi", 5000, 800, 1000, 400, 300, 3}, {"courier", 4000, 600, 900, 350, 250, 2}}) do
    local text = slurp(ROOT .. "/" .. f[1] .. "/main.lua")
    has(text, string.format("price = %d, hire = %d, takes = %d, wage = %d, repair = %d", f[2], f[3], f[4], f[5], f[6]), f[1])
  end
  local job = slurp(ROOT .. "/taxi/job.lua")
  has(job, "my.lived = math.max(0, math.min(3, (my.lived or 3) + seconds / 2400))", "a firm")
  for b = 1, 3 do
    local by = ECON[b].M.mode().shops > 1 and 2 or 1
    local net, price = by * 3 * (1000 * 0.92 - 400 - 0.08 * 300), ECON[b].M.mode().cost * by * (5000 + 3 * 800)
    expect(net / DAY <= BEST[b], string.format("%s: a taxi firm with three drivers brings %s a day, for %s", NAMES[b], money(net), money(price)))
    expect(price / net >= 3 and price / net <= 30, string.format("%s: and has paid for itself in %.0f days", NAMES[b], price / net))
  end
end
do                                                -- cars: Car trade's own deals, and the way through Market apps to a dealer
  local g, x = run("car-trade", {"mine", "newAds", "worth", "BY", "FAULTS", "KINDS"})
  lived("car-trade", "better-life/parts/car-trade/main.lua", 2400)
  local my, n, gain = x.mine(), 0, 0
  my.deals = 10                                   -- all kinds are open
  for day = 1, 28 do for salt = 1, 20 do
    g.day, my.salt = day, salt * 100
    x.newAds()
    local list = {}
    for _, a in ipairs(my.ads) do                 -- a tenth bargained off; sold as it is, or looked over, put right and sold to a careful buyer
      local w = x.BY[a.model].worth
      local paid, fix = a.price * 0.9, w * (1 - a.state) * 0.4 + 150
      for id in pairs(a.faults) do if id ~= "stolen" then fix = fix + w * x.FAULTS[id].cost end end
      list[#list + 1] = a.faults.stolen and -paid * 0.45 or math.max(x.worth(a) * 0.95 - paid, w * 0.975 - paid - fix)
    end
    table.sort(list, function(a, b) return a > b end)
    n, gain = n + 1, gain + math.max(0, list[1]) + math.max(0, list[2])
  end end
  way("car-trade", "Used cars: the best two of four ads a day", gain / n, 2 / 3, 0.6)
  local mine = {dice = function(seed) local s = (math.floor(seed) * 2654435761 + 1013904223) % 4294967296
    return function() s = (s * 1664525 + 1013904223) % 4294967296 local v = s ~ (s >> 15) return (v * 2246822519 % 4294967296) / 4294967296 end end,
    clamp = function(v, a, b) return math.max(a, math.min(b, v)) end}
  local C = load(slurp(ROOT .. "/better-life/parts/market/cars.lua"), "=cars")()({read_file = function(f) return slurp(ROOT .. "/better-life/parts/market/" .. f) end}, mine)
  local most = -math.huge
  for _, k in ipairs(x.KINDS) do for _, c in ipairs(k.cars) do if C.get(c[1]) then
    local paid = k.worth * c[3] * k.least
    most = math.max(most, C.dealer({model = c[1], state = 95, miles = 60000, paid = paid}) - paid)
  end end end
  expect(most <= 0, "no car of Car trade brings more at the dealer of Forecourt than it cost (" .. math.floor(most) .. ")")
  for day = 1, 120 do for _, o in ipairs(C.offers(day)) do
    local fix = C.repair(o)
    most = math.max(most, C.dealer({model = o.model, state = 100, miles = o.miles, paid = o.floor, spent = fix}) - o.floor - fix, C.dealer({model = o.model, state = o.state, miles = o.miles, faults = o.faults, paid = o.floor}) - o.floor)
  end end
  expect(most <= 0, "no used car of Forecourt either, bargained down and put right")
  WAYS.cars = {}
  for _, r in ipairs(C.list) do WAYS.cars[#WAYS.cars + 1] = r.price end
  table.sort(WAYS.cars)
end
do                                                -- races, duels, big jobs, the black market: sums of the best case
  lived("street-race", "street-race/modes.lua", 4500)
  local text = slurp(ROOT .. "/street-race/main.lua")
  has(text, "PRIZE_TIME, PRIZE_RIVAL, PRIZE_TASK, PRIZE_LENGTH = 1000, 1500, 250, 1500", "street-race")
  way("street-race", "Two prize races, three rivals, two tasks each", 2 * (1000 + 3 * 1500 + 2 * 250), 1.25, 0.25)
  lived("speed-records", "speed-records/main.lua", 4500)
  way("speed-records", "Three duels for $2,000 won, one lost", 2 * 2000, 1.25, 0.25)
  lived("big-jobs", "big-jobs/main.lua", 7200)
  local _, x = run("big-jobs", {"TARGETS"})
  local top = 0
  for _, t in ipairs(x.TARGETS) do top = math.max(top, (t.low + t.high) / 2) end
  way("big-jobs", "The safe, once in three days", top / 3, 2 / 3, 0.15, "weighed")
  lived("backroom", "better-life/parts/backroom/main.lua", 2400)
  way("backroom", "The car they want", 1500, 2 / 3, 0.17, "weighed")
  way("photo-mode", "Pictures for the paper", 900 * 3, 2 / 3, 0.4, "weighed")
  way("bounty", "Three people for the bail office", 1500 * 3, 2 / 3, 0.6, "weighed")
end
for _, w in ipairs(WAYS) do
  for b = 2, 3 do
    local sum = w.sum * (w.note == "weighed" and ECON[b].M.mode().pay or 1)
    w[b] = sum / w.hours
    expect(w[b] <= (TOP * (1 + BAND)), string.format("%s, %s: over and over, with sleep in between, %s an hour at the most", NAMES[b], w.name, money(w[b])))
  end
  w[1] = w.sum / w.hours
end

-- ---------------------------------------------------------------------------------------------------- three players, 60 days of the game each
-- careful   an hour of one job a day, a modest life, saves for a car and then for a home
-- average   an hour of changing jobs, a prize race every other day, spends a tenth on fun, lives comfortably once it is earned
-- greedy    plays the whole day of the game, two hours: first every other way to money that pays more than work, as often as it lets
--           them, then the best job; buys a firm and three shops as soon as that is possible; lives on nothing
local STEPS = {0, 8, 20, 40, 70}                  -- job.lua: jobs done for each rank
local JOBS_HOUR, DAYS, CAR, HOME = 12, 60, 40000, 79000
local function rankAt(jobs) local r = 1 for i = 2, 5 do if jobs >= STEPS[i] then r = i end end return r end
local function living(b, level)                   -- dollars a day: Economy's own table
  local e = ECON[b]
  e.cfg.life = level
  local old = e.LIFE[level]
  local l = e.M.life(old)
  if e.M.monthly() then return l[2] + l[3] + l[4] + l[5] end
  return l[2] + (l[3] + l[4] + l[5]) / 7
end
local TAX, SALES = ECON[1].cfg.tax / 100, ECON[1].cfg.sales / 100
local function play(b, who)
  local e, money_, jobs, hours, lowest = ECON[b], 1000, 0, 0, 1000
  local r = {who = who, lowest = 0, worked = 0, other = 0, spent = 0}
  local cost, pay = e.M.mode().cost, e.M.mode().pay
  local shops, firm = 0, false
  for day = 1, DAYS do
    local rank, income, other = rankAt(jobs), 0, 0
    local best, sum = 0, 0
    for _, id in ipairs(ORDER) do local v = hourly(b, id, rank); best, sum = math.max(best, v), sum + v end
    local work = 1
    if who == "greedy" then
      work = DAY
      for _, w in ipairs(WAYS) do
        local sum_ = w.sum * (w.note == "weighed" and pay or 1)
        if sum_ / w.busy > best and work > w.busy then other, work = other + sum_, work - w.busy end
      end
    end
    income = work * (who == "careful" and hourly(b, "taxi", rank) or who == "average" and sum / #ORDER or best)
    jobs, hours = jobs + work * JOBS_HOUR, hours + (who == "greedy" and DAY or 1)
    if who == "average" and day % 2 == 0 then other = other + 1000 + 1500 + 250 end
    if who == "greedy" then
      if shops == 3 then other = other + WAYS.shops[b].net end
      if firm then other = other + 3 * 496 * (e.M.mode().shops > 1 and 2 or 1) end
    end
    local level = who == "greedy" and 1 or who == "careful" and (b == 3 and rank < 3 and 2 or 3) or rank >= 4 and living(b, 4) <= income / 2 and 4 or 3
    local fixed = living(b, level) + 30 + 40 / 7 + 12 / 7 + (r.home and HOME * 0.01 / 7 or 0) + 60 * (1 + SALES)      -- insurance, road tax, a little food
    local fun = who == "average" and (income + other) * 0.1 or 0
    local bad = day % 7 == 0 and 500 * cost * 0.2 or 0      -- once a week something happens, and the insurance pays most of it
    money_ = money_ + (income + other) * (1 - TAX) - fixed - fun - bad
    r.worked, r.other, r.spent = r.worked + income, r.other + other, r.spent + fixed + fun + bad + (income + other) * TAX
    lowest = math.min(lowest, money_)
    if who == "greedy" then
      if not firm and rank >= 4 and money_ > 7400 * cost * 2 then firm = true; money_ = money_ - 7400 * cost * (e.M.mode().shops > 1 and 2 or 1) end
      if shops == 0 and money_ > WAYS.shops[b].price then shops = 3; money_ = money_ - WAYS.shops[b].price; r.shops = day end
    end
    if not r.car and money_ > CAR * (1 + SALES) + 3000 then r.car = hours; money_ = money_ - CAR * (1 + SALES)
    elseif r.car and not r.home and money_ > HOME + 3000 then r.home = hours; money_ = money_ - HOME end
  end
  r.left, r.lowest, r.hours = money_, lowest, hours
  return r
end
local RESULT = {}
for b = 1, 3 do
  RESULT[b] = {}
  for _, who in ipairs({"careful", "average", "greedy"}) do RESULT[b][who] = play(b, who) end
  local c, a, g = RESULT[b].careful, RESULT[b].average, RESULT[b].greedy
  expect(c.lowest >= 0 and a.lowest >= 0, string.format("%s: who works an hour a day never goes broke (lowest %s and %s)", NAMES[b], money(c.lowest), money(a.lowest)))
  expect(c.left > 0 and (c.car ~= nil or b == 3), NAMES[b] .. ": and has a car of their own within 60 days")
  if b > 1 then expect((g.worked + g.other) / g.hours <= 4 * (c.worked + c.other) / c.hours, string.format("%s: greed brings %.1f times what an hour of care brings, four times at the most", NAMES[b], (g.worked + g.other) / g.hours / ((c.worked + c.other) / c.hours))) end
end

-- ---------------------------------------------------------------------------------------------------- what things cost in hours of work
local homes = {}
for line in (slurp(ROOT .. "/better-life/parts/home/homes.txt") or ""):gmatch("[^\r\n]+") do
  local p = line:match("^%w+|%w+|[^|]*|[^|]*|[^|]*|[^|]*|[^|]*|[^|]*|(%d+)|")
  if p then homes[#homes + 1] = tonumber(p) end
end
table.sort(homes)
expect(#homes >= 20 and #WAYS.cars >= 50, #homes .. " homes and " .. #WAYS.cars .. " cars have a price")
local function per(b, r) local s = 0 for _, id in ipairs(ORDER) do s = s + hourly(b, id, r) end return s / #ORDER end
local function hoursOf(b, price) return price / (per(b, 3) * (1 - TAX) - living(b, 3)) end      -- of what is left of an hour of work a day, in the middle rank
expect(homes[1] / per(2, 1) <= 1, string.format("Balanced: the cheapest home (%s) is no more than an hour of work", money(homes[1])))
expect(hoursOf(2, CAR) >= 4 and hoursOf(2, CAR) <= 15, string.format("Balanced: a car of %s is %.1f hours away", money(CAR), hoursOf(2, CAR)))
expect(hoursOf(2, HOME) >= 8 and hoursOf(2, HOME) <= 30, string.format("Balanced: a home of %s is %.1f hours away", money(HOME), hoursOf(2, HOME)))
expect(hoursOf(3, HOME) <= 60, string.format("Strict: a home of %s is %.1f hours away", money(HOME), hoursOf(3, HOME)))
expect(homes[#homes] / per(2, 5) <= 150, string.format("Balanced: the dearest home (%s) is %.0f hours of work in the highest rank", money(homes[#homes]), homes[#homes] / per(2, 5)))
expect(WAYS.cars[#WAYS.cars] / per(2, 5) <= 150, string.format("Balanced: the dearest car (%s) is %.0f hours", money(WAYS.cars[#WAYS.cars]), WAYS.cars[#WAYS.cars] / per(2, 5)))

-- ---------------------------------------------------------------------------------------------------- the table
print("dollars an hour, rank 1 / 3 / 5" .. string.rep(" ", 10) .. NAMES[1] .. string.rep(" ", 13) .. NAMES[2] .. string.rep(" ", 14) .. NAMES[3])
for _, id in ipairs(ORDER) do
  local s = string.format("  %-28s", id)
  for b = 1, 3 do s = s .. string.format("%7.0f%7.0f%7.0f |", hourly(b, id, 1), hourly(b, id, 3), hourly(b, id, 5)) end
  print(s)
end
print("other ways, the best case: dollars an hour of play until it can come again; how long it takes")
for _, w in ipairs(WAYS) do print(string.format("  %-52s%8.0f%8.0f%8.0f   %3.0f of %3.0f min", w.name, w[1], w[2], w[3], w.busy * 60, w.hours * 60)) end
print("three grown shops with managers: a day, and what they cost")
for b = 1, 3 do print(string.format("  %-12s%-12s%9s a day%12s", NAMES[b], WAYS.shops[b].name, money(WAYS.shops[b].net), money(WAYS.shops[b].price))) end
print("60 days of the game     an hour      by work       other       spent        left     car    home   shops (day)")
for b = 1, 3 do for _, who in ipairs({"careful", "average", "greedy"}) do
  local r = RESULT[b][who]
  print(string.format("  %-10s%-10s%12s%13s%12s%12s%12s%8s%8s%8s", NAMES[b], who, money((r.worked + r.other) / r.hours), money(r.worked), money(r.other), money(r.spent), money(r.left), r.car and string.format("%.0f h", r.car) or "-", r.home and string.format("%.0f h", r.home) or "-", r.shops or "-"))
end end
print("hours of work, one a day, living modestly   as before / Balanced / Strict")
for _, t in ipairs({{"the cheapest home", homes[1]}, {"a home in the middle of the list", homes[(#homes + 1) // 2]}, {"a good home", HOME}, {"the dearest home", homes[#homes]}, {"a car in the middle of the list", WAYS.cars[(#WAYS.cars + 1) // 2]}, {"the dearest car", WAYS.cars[#WAYS.cars]}}) do
  print(string.format("  %-34s%10s%8.1f%8.1f%8.1f", t[1], money(t[2]), hoursOf(1, t[2]), hoursOf(2, t[2]), hoursOf(3, t[2])))
end
print(failed == 0 and "PASS " .. checks .. " checks" or "FAIL " .. failed .. " of " .. checks .. " checks")
os.exit(failed == 0 and 0 or 1)
