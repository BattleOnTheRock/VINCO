-- Work: one board for every job, how reliable you are, ranks for all of them, small jobs for a start, and a firm of your own. Built-in
-- mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on. In testing: the small jobs have not been seen in the game.
--   the board      a page of the Browser on the phone, and here in the menu. It asks "job_ask", the jobs answer "job_offer", and what you
--                  take goes back as "job_take". Switched off, every job works from its own page as before
--   reliability    0 to 100, over all jobs: a job well done brings 3 or 4, one broken off costs 8. Good offers want a good name
--   ranks          1 to 5. A job that counts its own says so in its offer; for the others we count (3, 8, 16, 30 good jobs)
--   conditions     Police duty wants a clean record (nothing open, no conviction, no probation), other work does not ask for it, Taxi few points, a pilot and a skipper their licence. A part that is not there
--                  asks for nothing
--   pick of the day  from a reliability of 70: one offer that brings a quarter more, paid by us when it is done with four stars
--   small.lua      crates, sweeping, keeping watch, washing a car, seeing somebody home safely; at rank 5 a firm with helpers
--   steady.lua     a steady job: application, contract, trial, a boss, missed shifts, a warning, the end of it, a reference
--   courses.lua    five courses at the job centre; centre.lua: its counters, unemployment pay, a fresh start after prison
--   round.lua      the engine that plays an interview or a course (City careers has the same one)
--   desk.lua       the adviser at the job centre, the foremen, the reasons behind your name, a missed job and the way back, the reference
-- Events: "work" {reliability, ranks} every ten seconds, "job_over" and "income" for our own jobs, "docs" (work record, reference; payslips
-- while Economy is silent), "vouch" as the answer to "vouch_ask", "job", "job_change", "job_reference", "courses", "course_done". Heard: "job_offer", "job_over", "record", "licence", "economy", "body".
-- A wage the wallet has no room for is kept (my.owed) and paid as soon as there is room.
-- One job at a time: "job_on" of the others is kept by "from/id" (forgotten after an hour and after a load), ours is sent for a small job,
-- an interview and a course, said again every 20 minutes and taken back when the part stops. A "job_over" with why = "cut short" costs
-- nothing. In testing, like the rest: not seen in the game yet.

local ID = "work"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local V = load(vh.read_file("vouch.lua"), "=vouch")()(vh, ID)      -- bookings of the account
local KEEP, STEPS = 12, {0, 3, 8, 16, 30}
local NAMES = {"Day labourer", "Steady hand", "Somebody they ask for", "Contractor", "Boss"}
local OPENS = {"", "Keeping watch and washing cars are open to you", "Seeing somebody home safely is open to you", "Large jobs: more to do, more to earn", "You may open a firm with helpers"}
local PICK_FROM, PICK_MORE = 70, 0.25
local cfg
local page = vh.page("Work")
local function log(...) vh.log("work: " .. string.format(...)) end
local function say(text) vh.notify("Work: " .. text) end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function whole(v) return math.floor(tonumber(v) or 0) end
local function money(v) return "$" .. math.floor(v + 0.5) end
local function words(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end

-- ---------------------------------------------------------------------------------------------------- what we remember, for each character
local who, my = nil, nil
local played = vh.store.get("played", nil)        -- who was played last, also before the game was started
local function save() if who then vh.store.set("who_" .. who, my) end end
local steady, courses, centre                     -- steady.lua, courses.lua, centre.lua
local swapped, leaving                            -- what is going on ends before somebody else is read; leaving: just now
local function load_()
  local p = S.me()
  if not p then return my end
  local key = string.format("%X", vh.model_key(p) or 0)
  if key == who or leaving then return my end
  if my and swapped then leaving = true; local ok, err = pcall(swapped); leaving = nil; if not ok then log("the other character: %s", tostring(err)) end end      -- my is still whoever was played until now
  who = key
  local s = vh.store.get("who_" .. key, nil)
  s = type(s) == "table" and s or {}
  my = {name = clamp(whole(s.name or 50), 0, 100), jobs = {}, list = {}, firm = type(s.firm) == "table" and s.firm or nil, day = tonumber(s.day), pick = words(s.pick, 90), served = s.served == true,
    why = {}, watched = math.max(0, whole(s.watched)), fore = {}, owed = clamp(whole(s.owed), 0, 1000000), back = clamp(whole(s.back), 0, 20000), word = tonumber(s.word), called = tonumber(s.called)}
  for _, w in ipairs(type(s.why) == "table" and s.why or {}) do
    if type(w) == "table" and words(w.text, 90) and #my.why < 8 then my.why[#my.why + 1] = {text = words(w.text, 90), by = whole(w.by), day = whole(w.day)} end
  end
  for id, f in pairs(type(s.fore) == "table" and s.fore or {}) do
    if type(f) == "table" and words(id, 20) then my.fore[id] = {good = math.max(0, whole(f.good)), bad = math.max(0, whole(f.bad)), last = (f.last == "good" or f.last == "bad") and f.last or nil, foul = tonumber(f.foul)} end
  end
  local m = s.miss
  if type(m) == "table" and words(m.id, 20) and words(m.title, 60) and tonumber(m.day) then my.miss = {id = m.id, title = words(m.title, 60), day = whole(m.day)} end
  for id, j in pairs(type(s.jobs) == "table" and s.jobs or {}) do
    if type(j) == "table" and words(id, 40) then my.jobs[id] = {good = math.max(0, whole(j.good)), bad = math.max(0, whole(j.bad)), sum = math.max(0, whole(j.sum)), rank = tonumber(j.rank) and clamp(whole(j.rank), 1, 5) or nil, name = words(j.name, 40)} end
  end
  for _, l in ipairs(type(s.list) == "table" and s.list or {}) do
    if type(l) == "table" and words(l.title, 60) and #my.list < KEEP then my.list[#my.list + 1] = {title = words(l.title, 60), from = words(l.from, 40) or "", pay = math.max(0, whole(l.pay)), good = l.good == true, stars = clamp(whole(l.stars), 0, 5), minutes = math.max(0, whole(l.minutes)), day = whole(l.day)} end
  end
  steady.read(my, s)
  courses.read(my, s)
  centre.read(my, s)
  if played ~= key then                           -- the other one was played until now: what fell due meanwhile was not missed
    if played then steady.away(my) end
    played = key
    vh.store.set("played", key)
    save()
  end
  steady.date(my)                                 -- the shift in the calendar is theirs now
  return my
end
local function jobOf(id)
  local j = my.jobs[id]
  if not j then j = {good = 0, bad = 0, sum = 0}; my.jobs[id] = j end
  return j
end
local function rank(id)                           -- of a job: what it says itself, or what we count
  local j = my and my.jobs[id]
  if not j then return 1 end
  if j.rank then return j.rank end
  local r = 1
  for i = 2, 5 do if j.good >= STEPS[i] then r = i end end
  return r
end

local WATCHES = 3
local function guard() return my ~= nil and (my.watched >= WATCHES and my.name >= 40 or steady.guard()) end      -- a contract as a guard: Gun permits asks for one ("work", contracts)

-- ---------------------------------------------------------------------------------------------------- the offers
local offers = {}                                 -- "from|id" -> the offer, and when it came
local TITLE = {taxi = "Taxi fares", courier = "Courier jobs", ["city-jobs"] = "City jobs", ["police-duty"] = "Police duty", ["street-race"] = "Street races", bounty = "Bounty", ["photo-mode"] = "Photo mode",
               business = "Your own shops", work = "Small jobs", ["air-service"] = "Air service", harbour = "Harbour", ["train-driver"] = "Train driver", crew = "Crew", ["city-careers"] = "City careers"}
vh.on("job_offer", function(_, v)
  if type(v) ~= "table" or not words(v.from, 40) or not (words(v.id, 40) or tonumber(v.id)) or not words(v.title, 60) or not load_() then return end
  local from, id = v.from, tostring(v.id)
  offers[from .. "|" .. id] = {key = from .. "|" .. id, at_ = vh.ticks(), from = from, id = id, title = v.title:sub(1, 60), pay = tonumber(v.pay) and math.max(0, whole(v.pay)) or nil, minutes = tonumber(v.minutes), place = words(v.place, 40),
    at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and v.at or nil, need = words(v.need, 90), ok = v.ok ~= false, why = words(v.why, 80), rank = tonumber(v.rank), ranks = type(v.ranks) == "table" and v.ranks or nil}
  if tonumber(v.rank) and from ~= ID then
    local j = jobOf(from)
    local r = clamp(whole(v.rank), 1, 5)
    if from == "city-careers" and j.rank and j.rank > r then return end      -- five careers, each with ranks of its own: the best one counts
    j.rank = r
    j.name = type(v.ranks) == "table" and words(v.ranks[j.rank], 40) or nil
  end
end)
local askedAt = -1e9
local function ask() if vh.ticks() - askedAt > 5000 then askedAt = vh.ticks(); vh.emit("job_ask", {}) end end
local function board()                            -- what stands there now, by job and title
  local out, now = {}, vh.ticks()
  for k, o in pairs(offers) do if now - o.at_ > 25000 then offers[k] = nil else out[#out + 1] = o end end
  table.sort(out, function(a, b) if a.from ~= b.from then return (TITLE[a.from] or a.from) < (TITLE[b.from] or b.from) end return a.title < b.title end)
  while #out > 24 do table.remove(out) end
  return out
end

-- ---------------------------------------------------------------------------------------------------- what speaks against it
local record, recordAt, paper, paperAt, eco, ecoAt = nil, -1e9, nil, -1e9, nil, -1e9
vh.on("record", function(_, v) if type(v) == "table" then record, recordAt = v, vh.ticks() end end)
vh.on("licence", function(_, v) if type(v) == "table" and type(v.kinds) == "table" then paper, paperAt = v, vh.ticks() end end)
vh.on("economy", function(_, v) if type(v) == "table" then eco, ecoAt = v, vh.ticks() end end)
local function economy() return vh.ticks() - ecoAt < 60000 end
local function notNow(big)                        -- why S.free() says no, in words; big: with a capital, for a row
  local p = S.me()
  if not p or not S.alive(p) then return big and "Not while you are down" or "not while you are down" end
  if vh.has("mission") and vh.mission() ~= false then return big and "Not during a mission" or "not during a mission" end
  if vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", p) ~= 0 then return big and "Not while the police are after you" or "not while the police are after you" end
  return big and "Not now" or "not now"
end
local STATE = {none = "You need a licence for this", suspended = "Your licence is suspended", expired = "Your licence has run out"}
local function licence(kind)                      -- nil: nothing speaks against it
  if vh.ticks() - paperAt < 60000 then return STATE[paper.kinds[kind]] end
  local p = economy() and type(eco.papers) == "table" and eco.papers or nil
  if p and kind == "car" then return p.suspended and STATE.suspended or p.licence == false and STATE.none or nil end
end
local function points() return vh.ticks() - paperAt < 60000 and tonumber(paper.points) or economy() and type(eco.papers) == "table" and tonumber(eco.papers.points) or 0 end
local function clean()                            -- what speaks against somebody who has to have a clean record, or nil. A small matter counts, too:
  if vh.ticks() - recordAt >= 60000 then return nil end      -- only the police ask, and it is over after three days
  if (tonumber(record.open) or 0) > 0 then return "Only with a clean record" end
  if record.warrant then return "The police are looking for you" end
  local c, p = record.convicted, whole(record.probation)
  local function left(d) return d == 1 and "1 more day" or d .. " more days" end
  if type(c) == "table" then return "Convicted: " .. tostring(c.what or "an offence"):sub(1, 40) .. "." .. (whole(c.days) > 0 and " " .. left(whole(c.days)) or "") end
  return p > 0 and "On probation: " .. left(p) or nil
end
local CONDITION = {
  taxi = function() return licence("car") or points() > 6 and "Too many points on your licence" or nil end,
  courier = function() return licence("car") end,
  ["air-service"] = function() return licence("pilot") end,
  harbour = function() return licence("boat") end,
  ["police-duty"] = clean,
}
local function wants(o)                           -- how reliable they want you. A whole shift is weighed by five minutes of it
  local pay = o.pay and (o.minutes and o.minutes > 15 and o.pay * 5 / o.minutes or o.pay) or 0
  return pay >= 900 and 55 or pay >= 500 and 40 or pay >= 300 and 25 or 0
end
local function against(o)
  if not my then return "One moment" end
  if CONDITION[o.from] then local why = CONDITION[o.from]() if why then return why end end
  if my.name < wants(o) then return "They want somebody more reliable (" .. wants(o) .. ")" end
  return not o.ok and (o.why or "Not now") or nil
end

-- ---------------------------------------------------------------------------------------------------- the pick of the day
local desk                                        -- desk.lua
local function choosePick()                       -- one good offer a day, for somebody they know
  if not my or my.day == S.day() or my.name < PICK_FROM or desk.missed() then return end
  local good = {}
  for _, o in ipairs(board()) do if o.pay and not against(o) then good[#good + 1] = o end end
  if #good == 0 then return end
  local o = good[math.random(#good)]
  my.day, my.pick, my.served = S.day(), o.key, false
  save()
  log("pick of the day: %s", o.key)
end
local function isPick(o) return my and my.day == S.day() and my.pick == o.key and not my.served end

-- ---------------------------------------------------------------------------------------------------- what we pay
local function wage(sum, what)                    -- -> true, or false and why: then it is kept. One booking takes $5,000: what is more is kept, too
  local now = math.min(5000, sum)
  local ok, why = vh.cash_add(now)
  if ok then vh.emit("income", {from = ID, what = what, sum = now, kind = "wage", t = S.minute()}) else now = 0 end
  if sum > now then my.owed = math.min(1000000, my.owed + sum - now); save() end
  return ok and true or false, why
end
local function back(sum, what)                    -- money that is returned: into the account when the wallet is full
  local ok = sum <= 5000 and (vh.cash() or 0) + sum <= 20000 and vh.cash_add(sum) or V.add(sum, what)
  if ok then vh.emit("untaxed", {amount = sum, what = what}) end
  return ok
end
local function fetch(loud)                        -- the wages that were kept
  if not my or my.owed < 1 then if loud then say("no wages are kept for you") end return end
  local sum = math.min(5000, my.owed)
  if not loud and (vh.cash() or 1e9) + sum > 20000 then return end
  local ok, why = vh.cash_add(sum)
  if not ok then if loud then say("not paid: " .. tostring(why)) end return end
  my.owed = my.owed - sum
  save()
  vh.emit("income", {from = ID, what = "wages kept for you", sum = sum, kind = "wage", t = S.minute()})
  say(money(sum) .. " in wages, kept for you until now")
end

-- ---------------------------------------------------------------------------------------------------- taking one, and how it ended
local taken
local small                                       -- small.lua
local function take(o)
  local why = against(o)
  if why then return say(why) end
  taken = {key = o.key, from = o.from, id = o.id, title = o.title, at = vh.ticks(), pick = isPick(o)}
  log("taken: %s, %s", o.key, money(o.pay or 0))
  vh.emit("job_take", {from = o.from, id = o.id})
  if o.from ~= ID then say(o.title .. ". " .. (TITLE[o.from] or o.from) .. " tells you the rest") end
end
vh.on("job_over", function(_, v)
  if type(v) ~= "table" or not words(v.from, 40) or not load_() then return end
  local good, stars, pay = v.good == true, clamp(whole(v.stars or (v.good and 4 or 0)), 0, 5), math.max(0, whole(v.pay))
  local title = words(v.title, 60) or TITLE[v.from] or v.from
  local story = vh.has("mission") and vh.mission()
  if not good and (story or v.why == "cut short") then      -- the story called you away, or the job itself was called off: that is no breaking off
    log("over: %s, %s", v.from, story and "a mission came in between" or "cut short")
    desk.change(0, title .. (story and ": a mission came in between" or ": cut short, not your fault"))
    if taken and taken.from == v.from then taken = nil end
    if not story then steady.over(v, 0) end        -- a shift that was called off is moved
    return save()
  end
  local j, before, was = jobOf(v.from), my.name, rank(v.from)
  if good then j.good = j.good + 1 else j.bad = j.bad + 1 end
  j.sum = math.min(1e9, j.sum + pay)
  local small_ = v.from == ID and tostring(v.id) or nil
  desk.change(good and (stars >= 4 and 4 or 3) or v.why == "licence" and -3 or -8, good and string.format("%s: done, %d of 5 stars", title, stars) or title .. (({["never came"] = ": you never came", drunk = ": sent home, drunk", arrested = ": you were arrested", licence = ": your licence was gone"})[v.why] or ": broken off"))
  if small_ then
    if good and desk.makesGood(small_) then my.miss = nil; desk.change(4, title .. ": made good") say("made good. Nobody talks about it any more")
    elseif not good then desk.miss(small_, title) end
    desk.did(small_, good)
    if small_ == "guard" and good then
      my.watched = my.watched + 1
      if my.watched == WATCHES then vh.note{kind = "info", title = "Work", text = "You have a contract as a guard now. It is in your Documents"} end
    end
  end
  table.insert(my.list, 1, {title = title, from = v.from, pay = pay, good = good, stars = stars, minutes = math.max(0, whole(v.minutes)), day = S.day()})
  while #my.list > KEEP do table.remove(my.list) end
  log("over: %s, %s, %d stars, $%d, reliability %d -> %d", v.from, good and "good" or "broken off", stars, pay, before, my.name)
  if v.from == ID and rank(ID) > was then vh.note{kind = "info", title = "Work", text = "New rank: " .. NAMES[rank(ID)] .. ". " .. OPENS[rank(ID)]} end
  centre.over(good, pay)
  steady.over(v, pay)
  if my.name < 25 and before >= 25 then say("you break off too much. The good offers go to others for a while") end
  if taken and taken.from == v.from then
    if taken.pick and good and stars >= 4 and pay > 0 then      -- the quarter on top
      local more = math.min(300, math.floor(pay * PICK_MORE + 0.5))
      my.served = true
      if wage(more, "pick of the day") then vh.note{kind = "receipt", title = "Work", text = "Pick of the day, well done", amount = "+ " .. money(more)}
      else say(money(more) .. " for the pick of the day are kept for you, the wallet is full") end
    end
    taken = nil
  end
  save()
end)

-- ---------------------------------------------------------------------------------------------------- the small jobs
local body, bodyAt = nil, -1e9                    -- how you are, from Needs every two seconds: drunk, blood, look (0 to 100), cold (hours), ill
vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
local function bodyNow() return vh.ticks() - bodyAt < 30000 and body or nil end
desk = load(vh.read_file("desk.lua"), "=desk")()(vh, S, {ID = ID, say = say, log = log, clamp = clamp, money = money, cfg = function() return cfg or {} end, my = function() return load_() end, save = save,
  board = board, against = against, isPick = isPick, ask = ask, take = take, clean = clean, fetch = fetch, eco = function() return economy() and eco or nil end, running = function() return small.running() end})
small = load(vh.read_file("small.lua"), "=small")()(vh, S, {ID = ID, vouch = V, say = say, log = log, rank = function() return my and rank(ID) or 1 end, cfg = function() return cfg or {} end, clamp = clamp, money = money,
  my = function() return load_() end, save = save, names = NAMES, desk = desk, body = bodyNow, notNow = notNow, sloppy = function(what) steady.sloppy(what) end, pay = wage, off = function() if taken and taken.from == ID then taken = nil end end})
vh.on("player_spawned", function() load_() end)   -- before the engine hears of it: it cannot tell the other character from a load
-- What the files of the steady job share. busy: small jobs run beside the engine of the courses
local R = load(vh.read_file("round.lua"), "=round")()(vh, S, {name = "Work", log = log, people = function() return cfg == nil or cfg.scene end, cars = function() return cfg == nil or cfg.scene end})
small.round = function() return R.now() ~= nil end
swapped = function() taken = nil; small.stop("the other character"); R.stop("the other character") end
-- One job at a time, as onejob.lua of the job mods has it: a job of another mod ("job_on") is kept by "from/id", forgotten after an hour
-- without a word and after a load; ours is said again every 20 minutes and taken back when the part stops.
local HOUR, AGAIN = 3600000, 1200000
local shifts = {}                                 -- "from/id" -> since when: no small jobs, no course and no calls about work meanwhile
vh.on("job_on", function(_, v) if type(v) == "table" and v.from ~= ID and words(v.from, 40) then shifts[v.from .. "/" .. tostring(v.id)] = v.on == true and vh.ticks() or nil end end)
local roundOn, saidAt = false, 0
small.elsewhere = function() for _, at in pairs(shifts) do if vh.ticks() - at < HOUR then return true end end return false end
local shared = {ID = ID, say = say, log = log, money = money, clamp = clamp, save = save, board = board, against = against, pay = wage, back = back, desk = desk, body = bodyNow, my = function() return load_() end, cfg = function() return cfg or {} end, busy = function() return small.running() ~= nil or small.elsewhere() end, elsewhere = function() return small.elsewhere() end, notNow = notNow}
steady = load(vh.read_file("steady.lua"), "=steady")()(vh, S, shared, R)
shared.person = steady.person
courses = load(vh.read_file("courses.lua"), "=courses")()(vh, S, shared, R)
centre = load(vh.read_file("centre.lua"), "=centre")()(vh, S, shared, R, steady, courses)
shared.centre = centre.near
shared.free = function() return steady.fresh() or my ~= nil and my.dole ~= nil end
shared.applied = function() centre.did("an application") end
shared.learned = function() centre.did("a course") end
shared.lost = function(how) if how == "left" then my.notice = S.day() end end
desk.link{act = centre.act, boss = steady.contact, remark = steady.remark}
vh.on("job_ask", function()
  if load_() then steady.tell() end
  if not load_() or vh.has("mission") and vh.mission() then return end
  for _, o in ipairs(small.offers()) do vh.emit("job_offer", o) end
end)
vh.on("job_take", function(_, v) if type(v) == "table" and v.from == ID then small.start(tostring(v.id)) end end)

-- ---------------------------------------------------------------------------------------------------- every ten seconds, and once a second
local toldAt, last, lookedAt, tonedAt = -1e9, nil, -1e9, -1e9
local function tell()
  local ranks = {}
  for id in pairs(my.jobs) do ranks[id] = rank(id) end
  ranks[ID] = rank(ID)
  vh.emit("work", {reliability = my.name, ranks = ranks, contracts = {guard = guard()}})
end
vh.every(1000, function()
  if not load_() then return end
  local now = vh.ticks()
  if now - toldAt >= 10000 then
    toldAt = now
    tell()
    steady.tell()
    courses.tell()
    small.settle()
    if my.owed > 0 and not (vh.has("mission") and vh.mission()) then fetch(false) end
    if my.back > 0 and back(my.back, "a course that was cut short") then say("the fee of the course that was cut short is yours again, " .. money(my.back)); my.back = 0; save() end
    if not R.now() and not small.elsewhere() then desk.callPick() end
  end
  if now - lookedAt >= 2000 then
    lookedAt = now; steady.tick(); centre.tick()
    if last ~= S.day() then last = S.day(); ask() end      -- a new day: is there a pick
    choosePick()
  end
  local on = R.now() ~= nil                       -- an interview or a course: nobody begins a shift beside it
  if on then                                      -- the game's own arrest ends it before the load-like "player_spawned" does, so the fee of a course comes back
    local arrest = vh.native("TASK::IS_PED_BEING_ARRESTED", S.me())
    if arrest == true or type(arrest) == "number" and arrest ~= 0 then R.stop("arrested"); on = false end
  end
  if on ~= roundOn then roundOn, saidAt = on, now; vh.emit("job_on", {from = ID, id = "appointment", on = on}) end
  if now - saidAt >= AGAIN then                   -- still at it: said again, or the others take it for over after an hour
    saidAt = now
    if roundOn then vh.emit("job_on", {from = ID, id = "appointment", on = true}) end
    small.again()
  end
  if now - tonedAt >= 60000 then tonedAt = now; vh.emit("tone_ask", {}); vh.emit("city_day_ask", {}) end
end)
vh.on("player_spawned", function() taken, shifts = nil, {}; small.stop("the game was loaded"); load_() end)
vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then small.stop("arrested") end end)
vh.on("own_arrest", function() small.stop("arrested") end)
local function stopped()
  small.stop("switched off")
  if roundOn then roundOn = false; vh.emit("job_on", {from = ID, id = "appointment", on = false}) end      -- round.lua has ended it already
  save()
end
vh.on_stop(function() stopped() end)              -- by its name, so that the test can run what a switch-off runs

-- ---------------------------------------------------------------------------------------------------- on the phone
local function rankText(id) local j = my.jobs[id] or {good = 0} return rank(id) .. " of 5" .. (id == ID and ", " .. NAMES[rank(ID)] or j.name and ", " .. j.name or "") end
local function minutes(o) return o.minutes and math.floor(o.minutes) .. " min" or nil end
local function join(...) local out = {} for _, v in ipairs({...}) do if v and v ~= "" then out[#out + 1] = v end end return table.concat(out, ", ") end
vh.on("web_ask", function()
  if not load_() then return end
  ask()
  local items, pages = {{kind = "head", text = "Reliability", right = my.name .. " of 100", sub = my.name >= PICK_FROM and "They know your name" or my.name >= 40 and "People take you" or "Finish what you start"}, {kind = "bar", text = "Your name at work", value = my.name / 100, right = tostring(my.name), tone = my.name < 25 and "bad" or my.name < 50 and "warn" or "good"}}, {}
  if small.running() then items[#items + 1] = {kind = "button", text = "Break off: " .. small.running(), act = "stop", confirm = "Break it off? It costs you eight points of your name."} end
  items[#items + 1] = {kind = "section", text = "Job centre"}
  local first, more = centre.pages()
  for _, it in ipairs(first) do items[#items + 1] = it end
  for path, page_ in pairs(more) do pages[path] = page_ end
  local head
  for i, o in ipairs(board()) do
    if head ~= o.from then head = o.from; items[#items + 1] = {kind = "section", text = (TITLE[o.from] or o.from) .. ", rank " .. rank(o.from)} end
    local why = against(o)
    items[#items + 1] = {text = o.title, sub = isPick(o) and "Pick of the day, a quarter more" or why or join(minutes(o), o.place), right = o.pay and money(o.pay) or nil, tone = why and "quiet" or isPick(o) and "good" or nil, open = "o" .. i}
    pages["o" .. i] = {{kind = "head", text = o.title, right = o.pay and money(o.pay) or nil, sub = TITLE[o.from] or o.from}, {text = "Takes about", right = minutes(o) or "as long as you like"}, {text = "Your rank", right = rankText(o.from)},
      {text = "They want a reliability of", right = tostring(wants(o)), tone = my.name < wants(o) and "bad" or "good"}, {kind = "text", text = o.need or o.place or "Nothing special is needed."},
      {kind = "button", text = "Take it", act = "take:" .. o.key, why = why}}
  end
  if not head then items[#items + 1] = {kind = "text", text = "Asking around. Look again in a moment."} end
  items[#items + 1] = {text = "Your work record", open = "record"}
  table.insert(items, 3, {kind = "text", text = desk.ADVISER .. ": " .. desk.remark()})
  if my.owed > 0 then table.insert(items, 4, {kind = "button", text = "Fetch the wages kept for you", right = money(my.owed), act = "wages"}) end
  local r = {{kind = "head", text = "Work record", right = my.name .. " of 100"}, {text = "You work as", sub = "Economy asks you which", right = desk.registered()}, {text = "Reference", right = desk.noReference() or "in Documents"}}
  for id, j in pairs(my.jobs) do if j.good + j.bad > 0 then r[#r + 1] = {text = TITLE[id] or id, sub = j.good .. " done, " .. j.bad .. " broken off", right = "rank " .. rank(id)} end end
  if #r == 3 then r[4] = {kind = "text", text = "Nothing done yet."} end
  desk.reasons(r)
  pages.record = r
  small.site(items, pages)
  vh.emit("web_site", {from = ID, id = "jobs", name = "Job board", about = "Every job in the city, and your name", items = items, pages = pages})
end)
vh.on("web_do", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or not load_() then return end
  local act = tostring(v.act)
  local key = act:match("^take:(.+)$")
  if key then if offers[key] then take(offers[key]) else say("somebody else was faster") end
  elseif act == "stop" then small.stop("broken off")
  elseif act == "wages" then vh.after(0, function() fetch(true) end)
  elseif not centre.act(act) then small.act(act) end
end)
vh.on("docs_ask", function()
  if not load_() then return end
  local items, done, bad = {}, 0, 0
  for _, j in pairs(my.jobs) do done, bad = done + j.good, bad + j.bad end
  items[1] = {kind = "card", text = "Work record", sub = "What employers see", fields = {{"Reliability", my.name .. " of 100"}, {"Jobs done", tostring(done)}, {"Broken off", tostring(bad)}, {"Small jobs", "rank " .. rankText(ID)}}}
  for i, l in ipairs(my.list) do if i <= 8 then items[#items + 1] = {text = l.title, sub = (l.good and l.stars .. " of 5 stars" or "broken off") .. (l.minutes > 0 and ", " .. l.minutes .. " min" or ""), right = money(l.pay), tone = l.good and "good" or "bad"} end end
  local list = {{id = "record", name = "Work record", group = "Work", sub = done .. " jobs done", tone = "good", items = items}}
  local l
  for _, x in ipairs(my.list) do if not l and x.pay > 0 then l = x end end
  if not economy() and l then                      -- Economy writes better ones
    list[2] = {id = "slip", name = "Payslip", group = "Work", sub = l.title, tone = "good", items = {{kind = "card", text = "Payslip", sub = l.title, fields = {{"Work", l.title}, {"Time", l.minutes .. " min"}, {"Stars", l.stars .. " of 5"}, {"Paid", money(l.pay)}}}}}
  end
  if my.watched >= WATCHES then
    list[#list + 1] = {id = "guard", name = "Contract as a guard", group = "Work", sub = guard() and "In force" or "Rests: your reliability is below 40", tone = guard() and "good" or "warn",
      items = {{kind = "card", text = "Contract as a guard", sub = "By the hour, wherever a door has to be watched", fields = {{"Watches done", tostring(my.watched)}}}}}
  end
  desk.paper(list)
  steady.papers(list)
  courses.papers(list)
  vh.emit("docs", {from = ID, list = list})
end)
vh.on("day_ask", function(_, v)
  if not my or type(v) ~= "table" then return end
  local sum, count = 0, 0
  for _, l in ipairs(my.list) do if l.day == S.day() and l.good then sum, count = sum + l.pay, count + 1 end end
  if count > 0 then vh.emit("day_line", {from = "Work", text = count .. (count == 1 and " job, " or " jobs, ") .. money(sum)}) end
end)

-- ---------------------------------------------------------------------------------------------------- in the menu
page:section("Your name at work")
page:status("Reliability", function() return my and my.name .. " of 100" or "-" end)
page:status("Small jobs", function() return my and rankText(ID) or "-" end)
page:status("Doing now", function() return small.running() or "nothing" end)
page:status("The last reason", function() return my and desk.lastWhy() or "-" end)
page:status("To make good", function() local m = my and desk.missed() return m and m.title .. ", for half the pay" or "nothing" end)
page:help("A small job you broke off or never came to. Until you have done it once more there is no pick of the day and no reference. After seven days it is forgotten.")
page:status("You work as", function() return desk.registered() end)
page:help("Employed or self-employed: Economy asks you, here you only see it.")
page:status("Reference", function() return my and (desk.noReference() or "in Documents") or "-" end)
page:action("Ask Corinne Vale for a job", function() desk.advise() end)
page:help("Your adviser at the job centre, in your contacts too. She puts you down for the best offer you can have.")
page:status("Wages kept for you", function() return my and money(my.owed) or "-" end)
page:action("Fetch the wages", function() vh.after(0, function() fetch(true) end) end)
page:help("Wages your wallet had no room for. They come by themselves when there is room.")
page:section("Steady job")
local function mine() local j = my and my.steady return j and steady.BY[j.id] or nil end
page:status("You are employed as", function() local f = mine() return f and f.title .. ", " .. f.firm or "nowhere" end)
page:help("Apply on your phone (Browser, Job board, Firms that suit you), at a job centre, or here below.")
page:status("Your boss", function() local f = mine() return f and f.boss .. ", " .. steady.TEMPER[f.temper].word or "-" end)
page:status("Next shift", function() return my and steady.next() or "-" end)
page:help("The work itself starts where it belongs: on the board below, or on the page of that mod.")
page:status("Missed, and warnings", function() local j = my and my.steady return j and j.missed .. ", " .. j.warned or "-" end)
page:action("Call in sick", function() if load_() then steady.sick() end end)
page:help("Two days in two weeks, with part of the pay. Whoever works somewhere else on that day may be found out.")
page:action("Take a day off", function() if load_() then steady.off() end end)
page:help("One for four shifts done, at most three. With part of the pay.")
page:action("Talk about your pay", function() if load_() then steady.raise() end end)
page:action("Hand in your notice", function() if load_() then steady.quit() end end)
page:help("You get a reference. Unemployment pay begins three days later when you leave by yourself.")
local firm, firmNames = 1, {}
for i, f in ipairs(steady.FIRMS) do firmNames[i] = f.title end
page:choice("Firm", firmNames, firm, function(i) firm = i; ask() end)
page:status("They say", function() local f = steady.FIRMS[firm] return my and (steady.against(f) or f.firm .. ", about " .. money(steady.payOf(f)) .. " a shift") or "-" end)
page:action("Apply there", function() if load_() then ask() vh.after(700, function() steady.apply(steady.FIRMS[firm].id) end) end end)
page:help("Three questions. What you keep quiet about may come out later.")
page:section("Job centre")
page:action("Show me the nearest job centre", function() centre.show() end)
page:help("Six community centres have a counter, open from eight to six. The same pages are on the Job board of your phone.")
for _, c in ipairs(courses.LIST) do
  page:action(c.name, function() if load_() then courses.start(c.id) end end)
  page:help(c.about .. " About ten minutes, from seven in the morning to eight in the evening.")
end
page:status("Certificates", function() return my and tostring(#my.courses) or "-" end)
page:action("Ask for unemployment pay", function() if load_() then centre.begin() end end)
page:help("After four working days within twenty, for six days.")
page:action("Fetch today's money", function() if load_() then centre.pay() end end)
page:help("Do something for it first: apply somewhere, take a course, or come to the counter. Who worked has to say so.")
page:status("Unemployment pay", function() return my and (my.dole and my.dole.left .. " more days" or centre.noDole() or "you can have it") or "-" end)
page:section("The board")
page:info("On your phone: Browser, Job board. Or here, by number.")
local pick = 1
local numbers = {}
for i = 1, 24 do numbers[i] = tostring(i) end
page:choice("Offer number", numbers, pick, function(i) pick = i; ask() end)
page:status("That is", function()
  local o = my and board()[pick]
  return o and join(o.title, o.pay and money(o.pay) or nil, against(o)) or "no offer with that number"
end)
page:action("Take this offer", function()
  if not load_() then return end
  ask()
  local o = board()[pick]
  if o then take(o) else say("asking around. Try again in a moment") end
end)
page:section("Small jobs")
for _, k in ipairs(small.KINDS) do
  page:action(k.title, function() if load_() then small.start(k.id) end end)
  page:help(k.about)
end
page:action("Stop working", function() if small.running() then small.stop("broken off") else say("you are not working") end end)
page:help("A job you break off costs eight points of your name, and what you did until then is not paid.")
small.page(page)
cfg = page:settings({
  {id = "events", label = "Something can happen on the way", section = "Settings", default = true, help = "When you see somebody home: a car behind you, or a stop they want to make. A yes or no at the wheel."},
  {id = "foreman", label = "A foreman waits at small jobs (in testing)", default = true, help = "Somebody with a name, who remembers how you did last time. Nobody comes when three people of other mods are about."},
  {id = "calls", label = "Corinne calls about the pick of the day (in testing)", default = true, help = "Once a day, when nothing else is going on."},
  {id = "storm", label = "A storm moves your shift (in testing)", default = true, help = "Post, papers, refuse, freight and the yard stay at home while a storm of Storm season is on. Your boss says so, and you may come all the same."},
  {id = "notice", label = "They notice how you come to work (in testing)", default = true, help = "Drunk: sent home. Filthy or bloody: a remark, then trouble. In hospital or with a cold the shift is moved, a cell is forgiven once. With Needs, Hospital and Prison."},
  {id = "strict", label = "How strict your job is", options = {"As the rest of life", "Relaxed", "Serious", "Strict"}, default = 1, help = "Relaxed: a shift whenever you like. Serious: at a fixed time, with hours to spare. Strict: on time, and they want to see you before they take you."},
  {id = "scene", label = "People and a vehicle at courses (in testing)", default = true, help = "Needs experimental spawning. Off, or when nobody can come: a voice, and your own car."},
  {id = "centre", label = "Counters at the community centres (in testing)", default = true, help = "Off: the Job board on your phone does the same."},
  {id = "large", label = "Large jobs", default = false, help = "From rank 4: half as much again to do, and more than half as much again to earn."},
})
