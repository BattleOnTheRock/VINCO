-- Storm season: real bad weather is more than a picture. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0).
-- It only ever reads the weather of the game, it never sets it, and nothing here happens under a clear sky.
--   the warning   when the game's next weather is a storm, or one begins: a line in the news, and time to secure windows
--   secure        at the door of your homes and shops (parts Home and Small businesses tell where), by hand for nothing or by phone
--   the storm     every minute of it does damage to what is not secured; people need help: boards, sandbags, a way to a dry place
--                 ready.lua: a storm kit, sandbags, the neighbours' windows, the power cut, and things one can see (switch)
--   chasing       with a wind meter towards the worst of it and away in time; numbers and pictures are sold: chase.lua
--   afterwards    the damage of each place: repair it yourself for the material, pay a builder, or get the bill after two days.
--                 For forty minutes there is cleaning up to do in the streets
--   a tornado     tornado.lua: rare, announced a minute before, and it passes you (switch, off)
--   the streets   city.lua: people hurry home, emptier streets, branches and a closed lane afterwards, neighbours who clear up (switches, off)
-- Which weather counts is told by its name (vh.weather_name). How strong rain and wind are is written to the log, for nobody has
-- measured their scale in the game yet ("storm: weather").
-- Events: "storm_state" {state = warning/on/over, name, level}, "news" (weather), "bill" to Economy, "job_offer"/"job_over", "income", "deed", "mail"; hears "places", "job_ask", "job_take".
-- "storm_ask": whoever starts later asks, and "storm_state" is said again: warning, on, over, or calm under a clear sky. "job_on" {from, id, on} for a call-out you took up, the
-- cleaning and a chase, so that the job mods know of it; a job elsewhere comes first ("First finish the job you are doing"). In testing.
-- Pay that neither the wallet nor the account takes is kept (st.owed) and paid at a later look; each place swept is paid when it is done.

local S = load(vh.read_file("stage.lua"), "=stage-storm")()(vh, "storm")
local ID = "storm"
local cfg = {on = true, from = 2, warn = true, damage = true, calls = true}      -- filled below
local st = vh.store.get("storm", {})
if type(st) ~= "table" then st = {} end
st.secured, st.damage = type(st.secured) == "table" and st.secured or {}, type(st.damage) == "table" and st.damage or {}
local PER = {15, 40, 90}                           -- dollars of damage a minute: heavy rain, a thunderstorm, a hurricane
local places, drill = {}, nil                      -- your homes and shops by name; a drill: until when
local work, job, near                              -- what you do with your hands; a call-out or the cleaning; the prompt at a door
local dice = math.random
local seenWeather, lastAt = {}, nil
local function n(name, ...) return vh.native(name, ...) end
local function save() vh.store.set("storm", st) end
local function log(...) vh.log("storm: " .. string.format(...)) end
local function tr(text) return vh.translate and vh.translate(text) or text end
local modeAt = -1e9
vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -1e9 end end)      -- a mode with rules of its own (Outbreak), said every three seconds: the sky is its own
local function mission() return vh.mission and vh.mission() == true or vh.ticks() - modeAt < 10000 end
local function pay(sum, what, later)               -- into the wallet, and everybody is told where it came from. Refused: it waits, and nothing is lost
  if vh.cash_add(sum) or vh.bank_add(sum) then vh.emit("income", {from = ID, what = what, sum = sum, kind = "wage"}) return true end
  if later then return false end
  st.owed = type(st.owed) == "table" and st.owed or {}
  if #st.owed < 20 then st.owed[#st.owed + 1] = {sum = sum, what = what} end
  save()
  log("$%d for %s wait: neither the wallet nor the account takes them now", sum, tostring(what))
  vh.notify("Storm season: your money waits until your wallet takes it")
  return false
end
local function payOwed()                           -- at every look: what waited
  for i = #(type(st.owed) == "table" and st.owed or {}), 1, -1 do
    local o = st.owed[i]
    if type(o) ~= "table" or not tonumber(o.sum) or o.sum <= 0 or o.sum > 5000 then table.remove(st.owed, i) save()
    elseif pay(o.sum, o.what, true) then table.remove(st.owed, i) save() log("$%d paid that had waited", o.sum) end
  end
end

-- ---------------------------------------------------------------- the weather of the game
local function levelOf(name)                       -- 0 nothing, 1 heavy rain, 2 a storm, 3 a hurricane
  name = type(name) == "string" and name:lower() or ""
  if name:find("mission", 1, true) then return 0 end
  if name:find("hurricane", 1, true) or name:find("tropical storm", 1, true) or name:find("tornado", 1, true) then return 3 end
  if name:find("thunder", 1, true) or name:find("storm", 1, true) or name:find("hail", 1, true) then return 2 end
  return name:find("heavy", 1, true) and (name:find("rain", 1, true) or name:find("shower", 1, true)) and 1 or 0
end
local function name(hash)
  return hash and vh.weather_name and vh.weather_name(hash) or nil
end
local function weather()                           -- the level now and the next one, and the name
  if drill then
    if vh.ticks() < drill then return 2, 0, "Drill" end
    drill = nil
  end
  local sky, now, next = vh.has("weather") and vh.weather(), nil, nil      -- the one one sees; the game's "previous" one can be long gone
  if sky then now, next = sky.name, sky.next_name
  else now, next = name(n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME")), name(n("MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME")) end
  if type(now) == "string" and not seenWeather[now] then
    seenWeather[now] = true
    log("weather %s, rain %s, wind %s, next %s", now, tostring(n("MISC::GET_RAIN_LEVEL")), tostring(n("MISC::GET_WIND_SPEED")), tostring(next))
  end
  return levelOf(now), levelOf(next), now
end

-- ---------------------------------------------------------------- your homes and shops
vh.on("places", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" or v.from ~= "Homes" and v.from ~= "Businesses" then return end
  for name, p in pairs(places) do if p.from == v.from then places[name] = nil end end      -- sold in the meantime
  for _, p in ipairs(v.list) do
    if type(p) == "table" and type(p.name) == "string" and tonumber(p.x) and tonumber(p.y) and not p.name:find("^For sale") then
      local name = p.name:gsub(", %$%d+$", "")
      places[name] = {name = name, x = p.x, y = p.y, z = tonumber(p.z) or 0, from = v.from}
    end
  end
end)
local function count(t) local c = 0 for _ in pairs(t) do c = c + 1 end return c end
local function open() local c = 0 for name in pairs(places) do if not st.secured[name] then c = c + 1 end end return c end
local function damageOf(level, minutes, secured)   -- what a storm does to one place, in dollars
  local sum = (PER[level] or 0) * math.min(minutes, 20) * (secured and 0.1 or 1)
  if secured == "bags" then sum = sum * 0.3 end
  sum = math.floor(S.cost(sum) / 10 + 0.5) * 10
  return sum >= 50 and math.min(2500, sum) or 0
end

-- ---------------------------------------------------------------- work with your hands
local function hands()                             -- are they free?
  local p = S.me()
  return p and not S.car(p) and not work and S.free()
end
local function stopWork(why)
  if not work then return end
  work = nil
  vh.task_line("storm-work")
  local mine = S.me()
  if mine then S.still(mine) end
  if why then vh.notify(why) end
end
local function doWork(text, seconds, pose, done)
  if not hands() then return vh.notify("Not now") end
  local p = S.me()
  work = {text = text, at = vh.ticks(), long = seconds * 1000, where = S.pos(p), done = done}
  S.pose(p, pose)
end
local function workTick()
  if not work then return end
  local p = S.me()
  if not p or not S.alive(p) or mission() then return stopWork() end
  if S.far(S.pos(p), work.where) > 2.5 then return stopWork("You stopped before it was done") end
  local part = (vh.ticks() - work.at) / work.long
  if part >= 1 then
    local done = work.done
    stopWork()
    return done()
  end
  vh.task_line("storm-work", {left = tr(work.text), right = math.floor(part * 100) .. " %", progress = part})
end

local R = load(vh.read_file("ready.lua"), "=ready")()(vh, {S = S, st = function() return st end, cfg = function() return cfg end, places = function() return places end, save = save, doWork = doWork, log = log,
  drill = function() return drill ~= nil or st.drill == true end,
  pay = function(sum, what)
    if not vh.cash_take(sum) then return false end
    vh.emit("expense", {from = ID, what = what, sum = sum, kind = "home"})
    return true
  end})

-- ---------------------------------------------------------------- at the door
local function shut() if near then vh.note_close(near.id); near = nil end end
local function harm(name) for i, d in ipairs(st.damage) do if d.name == name then return d, i end end end
local function repaired(d, how)
  local _, i = harm(d.name)
  if i then table.remove(st.damage, i) end
  log("%s repaired: %s", d.name, how)
  save()
end
local function material(d) return math.max(10, math.floor(d.sum * 0.25 / 10 + 0.5) * 10) end
local function secure(name)
  st.secured[name] = true
  save()
  log("%s is secured", name)
  vh.notify(tr("The windows are secured") .. ": " .. name)
end
local function doors()                             -- a prompt at the door you stand at
  local p = S.me()
  if not p or S.car(p) or work or not S.free() then return shut() end
  local here = S.pos(p)
  local want
  for _, d in ipairs(st.damage) do if S.far(d, here) < 8 then want = {name = d.name, what = "repair", at = d, text = "Repair the storm damage", price = "$" .. material(d)} end end
  if not want and (st.phase == "warned" or st.phase == "storm") then
    for name, h in pairs(places) do if not st.secured[name] and S.far(h, here) < 8 then want = {name = name, what = "secure", at = h, text = "Secure the windows"} end end
  end
  if not want or near and (near.name ~= want.name or near.what ~= want.what) then shut() end
  if not want or near then return end
  near = want
  near.id = vh.prompt{text = want.text, price = want.price, at = {x = want.at.x, y = want.at.y, z = want.at.z}, radius = 3.5, on_use = function()
    shut()
    if want.what == "secure" then return doWork("Securing the windows", 6, "glass", function() secure(want.name) R.door(want.name) end) end
    doWork("Repairing the damage", 10, "workbench", function()
      local d = harm(want.name)
      if not d then return end
      if not vh.cash_take(material(d)) then return vh.notify("The material costs $" .. material(d)) end
      vh.emit("expense", {from = ID, what = "material", sum = material(d), kind = "home"})
      repaired(d, "by hand")
      vh.note{kind = "receipt", text = tr("Repaired") .. ": " .. d.name, amount = "$" .. material(d)}
    end)
  end}
end
local HAND = 120                                   -- what somebody costs who secures one place for you
local function secureAll()
  if st.phase ~= "warned" then return vh.notify(st.phase == "storm" and "Nobody goes out there now" or "There is no storm warning") end
  local c = open()
  if c == 0 then return vh.notify("Everything is secured") end
  local sum = math.min(5000, S.cost(HAND) * c)
  if not vh.cash_take(sum) then return vh.notify("That costs $" .. sum) end
  vh.emit("expense", {from = ID, what = "windows secured", sum = sum, kind = "home"})
  for name in pairs(places) do st.secured[name] = true end
  save()
  vh.note{kind = "receipt", text = "Somebody secures all your windows", amount = "$" .. sum}
end
local season = false                             -- City rhythm's storm season: a step earlier than you set
vh.on("city_day", function(_, v) season = type(v) == "table" and v.season == "storm" end)
vh.after(8000, function() vh.emit("city_day_ask", {}) end)
local economyAt = -1e9
vh.on("economy", function() economyAt = vh.ticks() end)
local function builder(d)                          -- a builder does it: a bill to Economy, else from the wallet
  if vh.ticks() - economyAt < 60000 then vh.emit("bill", {from = "Storm repairs", what = "storm damage: " .. d.name, amount = d.sum, kind = "damage"})
  elseif not vh.cash_take(d.sum) then return false end
  repaired(d, "by a builder, $" .. d.sum)
  return true
end
local function repairAll()
  if #st.damage == 0 then return vh.notify("Nothing is broken") end
  for i = #st.damage, 1, -1 do if not builder(st.damage[i]) then return vh.notify("Not enough money for all of it") end end
  vh.notify("A builder repairs everything")
end

-- ---------------------------------------------------------------- people who need help, and cleaning up
local function dropMark()
  if job and job.mark then vh.marker_remove(job.mark); job.mark = nil end
  if job and job.spot then vh.note_close(job.spot); job.spot = nil end
  R.away("rubbish")
end
local function mark(at, text, fn)                  -- the next place to go to, with a prompt there
  dropMark()
  job.mark = vh.marker_add({x = at.x, y = at.y, z = at.z}, "objective")
  if fn then job.spot = vh.prompt{text = text, at = {x = at.x, y = at.y, z = at.z}, radius = 4, on_use = fn} end
end
local function endJob(why, sum, points, stars)
  if not job then return end
  local j = job
  dropMark()
  R.away("heap") R.away("boards")
  job = nil
  stopWork()
  vh.task_line("storm-job")
  if j.goal then vh.emit("guide_off", {}) end
  log("%s ends: %s", j.kind, why)
  if j.q and not j.q.over then S.leave(j.q, why) end
  if sum and sum > 0 then pay(sum, j.title) end
  if points and points > 0 and j.q and S.there(j.q.ped) then vh.emit("known_add", {from = ID, who = tostring(j.q.ped), name = "Somebody from the storm", model = S.keep(j.q.ped), note = "you helped them when the storm came"}) end
  if points then S.deed("storm_" .. j.kind, {points = points, seen = "witness"}) end
  if j.asked then vh.emit("job_over", {from = ID, id = j.id, title = j.title, pay = (sum or 0) + (j.earned or 0), good = stars ~= nil and stars >= 3, stars = stars or 0, minutes = math.floor((vh.ticks() - j.at) / 60000 + 0.5)}) end
  if stars and stars >= 3 then st.helped = (tonumber(st.helped) or 0) + 1 save() end
end
local function around(far, spread)                 -- a point at the roadside, about FAR metres away
  local here = S.pos(S.me())
  if not vh.road_near then return nil end
  for _ = 1, 6 do
    local a = dice() * 2 * math.pi
    local at = vh.road_near({x = here.x + math.cos(a) * far, y = here.y + math.sin(a) * far, z = here.z})
    if at and S.far(at, here) > far - (spread or 20) and S.far(at, here) < far + (spread or 20) then return at end
  end
end
local chase = load(vh.read_file("chase.lua"), "=chase")()(vh, {S = S, st = function() return st end, cfg = function() return cfg end, save = save, log = log, pay = pay, around = around,
  busy = function() return job ~= nil or work ~= nil end, drill = function() return drill ~= nil or st.drill == true end})
-- When the state was said last. Under a clear sky "calm" is said every 50 minutes: sky.lua and the job mods take an hour of silence for
-- "Storm season is off" and ask the game's weather by its name then, which is a storm for them from the first thunder on.
local toldAt, CALM = -1e9, 50 * 60000
do local tell = R.tell R.tell = function(state) toldAt = vh.ticks() tell(state) end end
local city = load(vh.read_file("city.lua"), "=storm-city")()(vh, {S = S, st = function() return st end, cfg = function() return cfg end, save = save, log = log, around = around, doWork = doWork,
  busy = function() return job ~= nil or work ~= nil end, drill = function() return drill ~= nil or st.drill == true end})
local tornado = load(vh.read_file("tornado.lua"), "=tornado")()(vh, {S = S, st = function() return st end, cfg = function() return cfg end, save = save, log = log, places = function() return places end,
  dice = function() return dice() end, city = city, mission = mission, tr = tr})
local KIND = {}
function KIND.boards(q)                            -- three windows of a shop, side by side with its owner
  local left = 3
  R.things("boards", S.pos(q.ped))
  local function round()
    S.offer(q, "Hold the boards", function()
      doWork("Nailing boards", 5, "workbench", function()
        if not job then return end
        left = left - 1
        if left > 0 then return round() end
        vh.notify("All the windows are safe. Thank you!")
        endJob("done", job.pay, 3, 5)
      end)
    end)
  end
  round()
end
function KIND.sandbags(q)                          -- from the heap to the door, three times
  local door, left = S.pos(q.ped), 3
  local heap = {x = door.x + 9, y = door.y + 4, z = door.z}
  local take, put
  R.things("heap", heap)
  function take() mark(heap, "Take a sandbag", function() doWork("Lifting", 2, "box_up", function() if job then R.less("heap") put() end end) end) end
  function put()
    mark({x = door.x + 1.5, y = door.y, z = door.z}, "Put it down", function()
      doWork("Stacking", 2, "box_down", function()
        if not job then return end
        left = left - 1
        if left > 0 then return take() end
        vh.notify("That will keep the water out. Thank you!")
        endJob("done", job.pay, 3, 5)
      end)
    end)
  end
  S.offer(q, nil)
  take()
end
function KIND.shelter(q)                           -- on foot or in your car to a dry place
  local goal = around(150, 60) or around(90, 60)
  if not goal then return endJob("no dry place near") end
  S.offer(q, nil)
  S.still(q.ped)
  mark(goal)
  job.goal = goal
  vh.emit("guide_to", {name = "A dry place", x = goal.x, y = goal.y, z = goal.z, from = "Storm season"})
end
local NAMES = {boards = "Boards for a shop window", sandbags = "Sandbags for a door", shelter = "A way to a dry place", cleanup = "Clean up after the storm"}
local ORDER = {"boards", "sandbags", "shelter"}
local function hidden()                            -- where a passer-by walks who is not seen now, else a roadside further on
  local here = S.pos(S.me())
  for _, p in ipairs(vh.nearby_people(70, 24)) do
    local at = S.pos(p)
    if S.far(at, here) > 20 and not S.car(p) and not S.seen(at) then return {x = at.x + 1, y = at.y, z = at.z} end
  end
  local at = around(60, 25)
  return at and not S.seen(at) and at or nil
end
local function call(kind, asked)
  if job or chase.on() then return false, "you are busy" end
  if S.room() == 0 then return false, "too many people around" end
  local look, at = S.passer(), hidden()
  if not look or not at then return false, "nobody is near" end
  st.turn = (tonumber(st.turn) or 0) + 1
  kind = kind or ORDER[(st.turn - 1) % #ORDER + 1]
  job = {kind = kind, id = "callout", title = NAMES[kind], at = vh.ticks(), pay = math.min(5000, S.wage(kind == "shelter" and 40 or 110)), asked = asked}
  local mine = job
  local q, why = S.person{model = look, at = at, pose = kind == "shelter" and "arms" or "phone", name = "Somebody", text = "Help them", radius = 3, stay = 600000,
    on_use = function(o) if job == mine and not mine.began then mine.began = true; log("call-out: %s", kind); KIND[kind](o) end end,
    gone = function(reason) if job == mine then endJob(reason) end end}
  if not q then job = nil return false, why end
  job.q = q
  job.mark = vh.marker_add_for(q.ped, "friendly")
  vh.note{kind = "info", title = "Somebody needs help", text = tr(NAMES[kind]) .. ". " .. tr("They are marked on the map."), seconds = 8}
  log("somebody asks for help: %s", kind)
  return true
end
local function cleanup()                           -- four places in the streets around you, each is paid
  if job or chase.on() then return false end
  job = {kind = "cleanup", id = "cleanup", title = NAMES.cleanup, at = vh.ticks(), pay = math.min(1250, S.wage(40)), asked = true, spots = {}}
  for _ = 1, 4 do
    local at = around(25 + dice() * 30, 25)
    if at then job.spots[#job.spots + 1] = at end
  end
  if #job.spots == 0 then job = nil return false end
  local all, done, earned = #job.spots, 0, 0
  local function nextSpot()
    R.things("rubbish", job.spots[done + 1])
    mark(job.spots[done + 1], "Sweep up", function()
      doWork("Sweeping", 6, "sweep", function()
        if not job then return end
        done, earned = done + 1, earned + job.pay
        job.earned = earned
        pay(job.pay, job.title)                    -- each place when it is done: a death, an arrest or a load takes nothing that was earned
        if done < all then return nextSpot() end
        vh.notify("The street is clean")
        endJob("done", nil, 2, 5)
      end)
    end)
  end
  nextSpot()
  return true
end
local function stopJob()
  if not job then return vh.notify("You are not helping anybody") end
  endJob("you stopped", nil, nil, job.earned and 2 or nil)      -- what is done is paid already
end
local function jobTick()
  if not job then return end
  local p = S.me()
  if mission() then return endJob("a mission begins") end
  if job.kind == "cleanup" and vh.ticks() - job.at > 1200000 then return endJob("too late", nil, nil, job.earned and 2 or 1) end
  if not p or not job.began and job.q or work then return end
  vh.task_line("storm-job", {left = tr(job.title)})
  local q = job.q
  if not job.goal or not q then return end
  local here, at = S.pos(p), S.pos(q.ped)
  if S.far(here, job.goal) < 15 and S.far(at, job.goal) < 22 then
    vh.notify("Dry at last. Thank you!")
    return endJob("done", job.pay, 3, 5)
  end
  if vh.ticks() < (job.step or 0) then return end
  job.step = vh.ticks() + 4000
  local car = S.car(p)
  if car then
    if not S.car(q.ped) and S.far(here, at) < 12 then n("TASK::TASK_ENTER_VEHICLE", q.ped, car, 15000, 0, 1.5, 0) end
  elseif S.car(q.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", q.ped, 0, 0)
  else n("TASK::TASK_GO_TO_ENTITY", q.ped, p, -1, 2.0, 2.0) end
end
vh.on("job_ask", function()
  if not cfg.on then return end
  if cfg.chase ~= false and (st.phase == "storm" or st.phase == "warned") then
    local why = chase.why()
    vh.emit("job_offer", {from = ID, id = "chase", title = "Chase the storm", pay = math.floor(S.wage(240)), minutes = 10, place = S.area(), need = not chase.meter() and "a wind meter" or nil, ok = why == nil, why = why})
  end
  if not cfg.calls then return end
  local id = st.phase == "storm" and "callout" or st.phase == "after" and not st.drill and "cleanup"      -- after a drill there is nothing to clean up, and nobody pays for it
  if not id then return end
  local why = job and "You are busy" or S.engaged() == "work" and "First finish the job you are doing" or not S.free() and "Not now" or nil
  vh.emit("job_offer", {from = ID, id = id, title = id == "cleanup" and NAMES.cleanup or "Storm call-out", pay = math.floor(id == "cleanup" and S.wage(40) * 4 or S.wage(110)), minutes = 5, place = S.area(), ok = why == nil, why = why})
end)
vh.on("job_take", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if S.engaged() == "work" then return vh.notify("First finish the job you are doing") end
  if not S.free() then return vh.notify("Not now") end
  vh.after(100, function()
    local ok
    if v.id == "chase" then local why = chase.start() if why then vh.notify(why) end return end
    if v.id == "cleanup" and st.phase == "after" and not st.drill then ok = cleanup() elseif v.id == "callout" and st.phase == "storm" then ok = call(nil, true) end
    if not ok then vh.notify("There is nothing to do near you. Try another street") end
  end)
end)

-- ---------------------------------------------------------------- from the warning to the bill
local function warn(level)
  st.phase, st.secured, st.minutes, st.level, st.calm, st.wait, st.drill = "warned", {}, 0, level, nil, nil, drill ~= nil or nil
  R.fresh()
  tornado.fresh()
  R.tell("warning")
  vh.emit("places_ask", {})
  log("warning, level %d", level)
  if cfg.warn then
    if not drill then S.news(level >= 3 and "Hurricane warning. Secure your windows and stay inside" or "Storm warning. Secure your windows and stay inside", {kind = "weather", big = true}) end
    vh.after(1500, function()                      -- by then Homes and Small businesses have answered
      local c = open()
      vh.note{kind = "alarm", title = "Storm warning", text = c > 0 and string.format("%d of your places have open windows. Secure them at the door, or by phone.", c) or "People will need help out there.", seconds = 10}
    end)
  end
  save()
end
local function after()
  local hit, total = 0, 0
  if cfg.damage and not st.drill then
    for name, h in pairs(places) do
      local sum = damageOf(st.level, st.minutes * (0.8 + dice() * 0.4), st.secured[name]) + tornado.extra(name)
      if sum > 0 then
        local d = harm(name)
        if d then d.sum = math.min(5000, d.sum + sum) else st.damage[#st.damage + 1] = {name = name, x = h.x, y = h.y, z = h.z, sum = sum, day = S.day()} end
        hit, total = hit + 1, total + sum
      end
    end
  end
  R.tell("over")
  log("over after %.1f minutes, level %d: %d places hit, $%d", st.minutes, st.level, hit, total)
  if st.drill then vh.notify("The drill is over")
  else
    S.news(hit > 0 and "The storm is over. Glass and branches lie in the streets" or "The storm is over, and the city got off lightly", {kind = "weather"})
    if hit > 0 then
      vh.emit("mail", {from = ID, sender = "Storm season", subject = "Storm damage", text = string.format("%d of your places are damaged: $%d. Repair it at the door for a quarter, or a builder does it in two days and sends the bill.", hit, total)})
      vh.note{kind = "alarm", title = "The storm is over", text = string.format("%d of your places are damaged: $%d", hit, total), seconds = 10}
    else vh.note{kind = "info", title = "The storm is over", text = count(places) > 0 and "Your places are fine" or "There is cleaning up to do", seconds = 8} end
  end
  st.phase, st.secured, st.left, st.count = "after", {}, 40, (tonumber(st.count) or 0) + (st.drill and 0 or 1)
  save()
end
local savedAt = -1e9
local function saveSoon() if vh.ticks() - savedAt >= 60000 then savedAt = vh.ticks() save() end end      -- minutes that only count on: once a minute is enough
local function blown() if st.phase == "warned" or st.phase == "storm" then R.tell("over") end end      -- switched off in the middle: nobody waits for the end
local function look()                              -- every twenty seconds
  local now = vh.ticks()
  local passed = lastAt and math.min(60000, now - lastAt) / 60000 or 0      -- minutes since the last look; a pause does not count long
  lastAt = now
  if not S.me() or mission() or vh.paused and vh.paused() then return end      -- the weather of a mission is part of its story
  payOwed()
  for i = #st.damage, 1, -1 do
    local d = st.damage[i]
    if d.day > S.day() then                       -- an older save: that storm has not been yet, and nobody pays for it
      table.remove(st.damage, i)
      save()
    elseif S.day() - d.day >= 2 then
      if builder(d) then vh.notify(tr("A builder has repaired it") .. ": " .. d.name .. ", $" .. d.sum) end
    end
  end
  if not cfg.on then
    if st.phase then blown() st.phase = nil R.close() save() end
    return
  end
  local level, coming = weather()
  local from = season and cfg.season and math.max(1, cfg.from - 1) or cfg.from
  if st.phase == nil then
    if level >= from or coming >= from then warn(math.max(level, coming)) end
  elseif st.phase == "warned" then
    st.wait = (st.wait or 0) + passed
    if level >= from then
      if st.wait >= (st.drill and 0.5 or 2) then      -- two minutes for the windows
        st.phase, st.wait, st.level = "storm", nil, level
        save()
        log("it begins, level %d", level)
        R.tell("on")
        vh.emit("places_ask", {})
      end
    elseif coming < from and st.wait > 5 then st.phase, st.wait = nil, nil R.tell("over") save() log("it passed by") end
  elseif st.phase == "storm" then
    vh.emit("places_ask", {})
    if level >= from then
      st.minutes, st.calm = st.minutes + passed, nil
      if level > st.level then st.level = level end
      if not job and not work then R.dark() end
      if cfg.calls and not job and not chase.on() and st.minutes > 0.5 and S.mayCall() then
        vh.after(200, function() if not job and S.mayCall() and call() then S.called() end end)
      end
    else
      st.calm = (st.calm or 0) + passed
      if st.calm >= 1 then return after() end
    end
    saveSoon()
  else                                             -- afterwards: cleaning up, then all is as before
    st.left = (tonumber(st.left) or 0) - passed
    if level >= from and st.left < 20 and not drill or st.left <= 0 then st.phase, st.wait, st.drill = nil, nil, nil save() else saveSoon() end      -- the next one is a new one
  end
  if st.phase == nil and now - toldAt >= CALM then R.tell("calm") end
end
vh.every(20000, function() look() end)
vh.after(7000, function() vh.emit("places_ask", {}) end)
local told = {}                                    -- which of our jobs the job mods know of: id -> true
local function tellJobs(off)                       -- a call-out you took up, the cleaning, a chase: one job at a time, here as everywhere
  local now = {}
  if not off then
    if job and (job.began or not job.q) then now[job.id or "callout"] = true end
    if chase.on() then now.chase = true end
  end
  for id in pairs(told) do if not now[id] then told[id] = nil vh.emit("job_on", {from = ID, id = id, on = false}) end end
  for id in pairs(now) do if not told[id] then told[id] = true vh.emit("job_on", {from = ID, id = id, on = true}) end end
end
vh.every(1000, function()
  if job then jobTick() end
  if chase.on() then chase.tick(vh.ticks()) end
  tellJobs()
  if st.phase == "warned" or st.phase == "storm" or #st.damage > 0 or near then doors() end
  R.ready()
  city.tick(vh.ticks())
  tornado.tick(vh.ticks())
end)
vh.on_frame(city.frame)
vh.on_frame(tornado.frame)
vh.every(250, function() if work then workTick() end end)
-- The state for whoever asks or comes later: warning, on, over while the cleaning up goes on, else calm. A drill was told to nobody.
local function again()
  if not cfg.on then return end
  R.tell(st.phase == "warned" and "warning" or st.phase == "storm" and "on" or st.phase == "after" and "over" or "calm")
end
local function letGo() tornado.stop("the game goes on"); chase.quit(); city.clear(); R.close(); R.clear(); stopWork(); shut(); if job then endJob("the game goes on") end end
local backAt = -1e9
vh.on("player_spawned", function()               -- sky.lua forgets what it heard there, and waits for it. Twice in a row: said once
  letGo()
  backAt = vh.ticks()
  vh.after(3000, function() if vh.ticks() - backAt >= 3000 then again() end end)
end)
vh.on_stop(function() letGo(); tellJobs(true); blown(); save() end)
vh.on("talk_ready", again)                       -- somebody started after the storm did, or a save was loaded
local askedAt = -1e9
vh.on("storm_ask", function() if vh.ticks() - askedAt >= 2000 then askedAt = vh.ticks() again() end end)      -- a part that was switched on in the middle of it; four that ask at once get one answer
vh.after(4000, again)

-- ---------------------------------------------------------------- the phone, the page
local PHASE = {warned = "a storm warning", storm = "it is here", after = "cleaning up"}
local function harmText()
  local sum = 0
  for _, d in ipairs(st.damage) do sum = sum + d.sum end
  return #st.damage == 0 and "none" or string.format("%d places, $%d", #st.damage, sum)
end
vh.on("contacts_ask", function()
  local acts = {}
  if st.phase == "warned" and open() > 0 then acts[1] = {act = "secure", text = "Secure all my windows", right = "$" .. math.min(5000, S.cost(HAND) * open())} end
  if (st.phase == "warned" or st.phase == "storm") and R.kit() == 0 then acts[#acts + 1] = {act = "kit", text = "A storm kit: water, tins, a lantern", right = "$" .. S.cost(45)} end
  if chase.on() then acts[#acts + 1] = {act = "back", text = "I turn back"} elseif not chase.why() then acts[#acts + 1] = {act = "chase", text = "I want to chase it", right = chase.meter() and "with your meter" or "$" .. S.cost(60)} end
  if #st.damage > 0 then acts[#acts + 1] = {act = "repair", text = "Repair everything", right = harmText()} end
  if #acts > 0 then vh.emit("contacts", {from = ID, list = {{id = "builder", name = "Storm repairs", sub = "Windows and storm damage", acts = acts}}}) end
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "secure" then secureAll() elseif v.act == "kit" then R.buy() elseif v.act == "chase" then local why = chase.start() if why then vh.notify(why) end elseif v.act == "back" then chase.stop() elseif v.act == "repair" then repairAll() end
end)
local page = vh.page("Storm season")
page:section("Status")
page:status("Storm", function() return PHASE[st.phase] or "none" end)
page:status("Weather of the game", function() return (select(3, weather())) or "unknown" end)
page:status("Your places, still open", function() local c = count(places) return c == 0 and "none known" or open() .. " of " .. c end)
page:help("Homes and shops of the parts Home and Small businesses. Without them there are only the people to help.")
page:status("Damage", harmText)
page:status("Storm kit", function() return R.kit() > 0 and "ready" or "none" end)
page:status("Storms / people helped", function() return (st.count or 0) .. " / " .. (st.helped or 0) end)
page:status("In the streets", city.text)
page:section("What you can do")
page:action("Somebody secures all my windows", secureAll)
page:help("$120 for each place, only while there is a warning. By hand at the door it costs nothing.")
page:action("Buy a storm kit", R.buy)
page:help("In testing. $45: water, tins and a lantern. It lies there until the power is out in a storm while you are at one of your places.")
page:action("A builder repairs everything", repairAll)
page:action("Stop helping", stopJob)
page:help("What is done is paid.")
page:action("Chase the storm", function() local why = chase.start() if why then vh.notify(why) end end)
page:help("In testing. In a storm or its warning. A wind meter costs $60. Drive towards the mark, measure, take pictures, and turn round when it does. The weather office or the television pays.")
page:action("Turn back from the storm", function() if chase.on() then chase.stop() else vh.notify("You are not chasing anything") end end)
page:action("Storm drill", function()
  if st.phase then return vh.notify("There is a storm already") end
  drill = vh.ticks() + 240000
  look()
end)
page:help("Four minutes as if there were a storm: the warning, the windows, somebody who needs help. No damage, and the weather stays as it is.")
page:action("Test: a tornado now", function() if tornado.on() then return tornado.stop() end if not tornado.begin(true) then vh.notify("Not now") end end)
page:help("In testing. A minute of warning, then it passes you. It costs nothing unless a real storm is on. Press again to end it.")
cfg = page:settings({
  {id = "on", label = "Storms matter", section = "Settings", default = true},
  {id = "from", label = "It begins with", options = {"Heavy rain", "A thunderstorm", "Only a hurricane"}, default = 2},
  {id = "season", label = "Earlier in storm season", default = true, help = "In testing. With City rhythm there are two weeks of storm season in its year: then it begins one step earlier than the row above says."},
  {id = "warn", label = "Warnings", default = true},
  {id = "damage", label = "Damage to homes and shops", default = true, help = "Up to $2,500 for a place that was not secured."},
  {id = "calls", label = "People need help", default = true, help = "One every ten minutes at most, never in a mission."},
  {id = "chase", label = "Storm chasing", default = true, help = "In testing. Only when you begin it. The game does not say where a storm is strongest: the place on the map is ours."},
  {id = "dark", label = "The power goes out", default = true, help = "In testing. Once in a storm, when you are at one of your homes or shops: a question what you do. Nothing gets darker in the game."},
  {id = "tornado", label = "A tornado now and then", default = false, help = "In testing. Not seen in the game yet, so it is off. Only in a real storm and one at the most, with a minute of warning: rare in a thunderstorm, one in five hurricanes. It passes you, throws cars and people about, and your places near its way have more damage."},
  {id = "things", label = "Sandbags, boards and rubbish I can see", default = false, help = "In testing. Real objects where you work and at a door with sandbags. Nobody has seen yet how they stand."},
  {id = "hurry", label = "People hurry home", section = "The streets", default = false, help = "In testing. Not seen in the game yet, so it is off. With the warning and in the storm up to six passers-by near you run or walk away quickly. Never people of the story."},
  {id = "empty", label = "Emptier streets", default = false, help = "In testing. Not seen in the game yet, so it is off. Fewer people stand about and fewer cars drive until the storm is over. While City rhythm runs it decides about both, and City traffic about the cars."},
  {id = "litter", label = "Branches and rubbish afterwards", default = false, help = "In testing. Not seen in the game yet, so it is off. They lie beside the roads around you, at two places at a time."},
  {id = "lane", label = "A closed lane afterwards", default = false, help = "In testing. Not seen in the game yet, so it is off. Once after a storm, with barriers and cones. If you stand before it in a car for a moment, it is gone."},
  {id = "sweepers", label = "Neighbours clear up", default = false, help = "In testing. Not seen in the game yet, so it is off. One or two people by day, where branches and rubbish lie, so it needs that row, too. You can help them. Nobody pays for it, but it is remembered."},
})
