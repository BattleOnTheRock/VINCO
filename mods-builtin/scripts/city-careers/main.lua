-- City careers: five careers to live on, an evening school and helping for nothing. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off
-- until you switch it on. In testing: not yet seen in the game.
--   a shift      about twenty minutes: report for work, stops, three things that come up, one decision, and back. It is kept after each step:
--                a mission, a death or a load only interrupts it, and you go on where you were
--   careers.lua  what the five are like: stops, scenes, decisions, papers to serve, what your boss says next time
--   school.lua   the evening school and helping
--   round.lua    the engine that plays a shift; Work has the same one for its courses
--   ranks        1 to 5 in each career, by shifts done well. 2: harder things come up. 3: long tours. 4: one mistake a shift is overlooked.
--                5: somebody you train carries half of it
--   money        the same in every career within a sixth. How well you did counts for three tenths, each finished subject at school 3 % more
--   conditions   "may_ask" (register), the licence, and the course when Work is there to teach it ("course_ask" -> "courses")
--   you          how you come to work ("body" of Needs): drunk, and your boss sends you home; filthy or bloody, a remark and half the tips, the second time
--                within ten days "job_trouble". In hospital ("hospital_state"): your boss knows when you are asked whether you go on. A licence that is
--                gone ends a shift at the wheel, paid as far as you came
--   with Work    it employs you, warns you and lets you go; it hears "job_on", "job_over" and "job_trouble". Without it you simply come and work
-- A wage the wallet has no room for is kept (my.owed) and paid as soon as there is room.

local ID = "city-careers"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local K = load(vh.read_file("careers.lua"), "=careers")()
local ORDER = {"postal", "server", "guard", "refuse", "lorry"}
local STEPS, BASE = {0, 2, 5, 10, 18}, {1333, 1917, 2500, 3083, 3667}
local OPENS = {"", "Harder things come up now", "Long tours are open to you: two more stops, a third more pay", "One mistake a shift is overlooked", "Somebody you train carries half: the work at each stop is done in half the time"}
local cfg
local page = vh.page("City careers")
local function log(...) vh.log(ID .. ": " .. string.format(...)) end
local function say(text) vh.notify("City careers: " .. text) end
local function whole(v) return math.floor(tonumber(v) or 0) end
local function clamp(v, a, b) return math.max(a, math.min(b, v)) end
local function word(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end

-- ---------------------------------------------------------------------------------------------------- what we remember, for each character
local who, my = nil, nil
local function save() if who then vh.store.set("who_" .. who, my) end end
local function runOf(r)                           -- a shift that was interrupted, as the store has it
  if type(r) ~= "table" or not K[r.id] or type(r.plan) ~= "table" or #r.plan < 2 or type(r.depot) ~= "table" or not tonumber(r.depot.x) or not tonumber(r.depot.y) then return nil end
  for _, e in ipairs(r.plan) do if type(e) ~= "table" or type(e[1]) ~= "string" then return nil end end
  r.at, r.marks, r.tips, r.day, r.minutes, r.debt = clamp(whole(r.at), 1, #r.plan), type(r.marks) == "table" and r.marks or {}, clamp(whole(r.tips), 0, 500), whole(r.day), math.max(0, tonumber(r.minutes) or 0), clamp(whole(r.debt), 0, 1000)
  r.depot = {x = tonumber(r.depot.x), y = tonumber(r.depot.y), z = tonumber(r.depot.z) or 0.0, r = tonumber(r.depot.r) or 0.0, open = r.depot.open == true or nil, name = word(r.depot.name, 60) or "the depot"}
  return r
end
local swapped
local function load_()
  local p = S.me()
  if not p then return my end
  local key = string.format("%X", vh.model_key(p) or 0)
  if key == who then return my end
  if my and swapped then swapped() end            -- the other one, without a load: a shift is not theirs
  who = key
  local s = vh.store.get("who_" .. key, nil)
  s = type(s) == "table" and s or {}
  my = {career = {}, school = type(s.school) == "table" and s.school or {}, lesson = tonumber(s.lesson), helped = math.max(0, whole(s.helped)), helpedOn = tonumber(s.helpedOn), owed = clamp(whole(s.owed), 0, 50000), run = runOf(s.run)}
  for _, id in ipairs(ORDER) do
    local c = type(s.career) == "table" and type(s.career[id]) == "table" and s.career[id] or {}
    my.career[id] = {done = math.max(0, whole(c.done)), bad = math.max(0, whole(c.bad)), sum = math.max(0, whole(c.sum)), turn = whole(c.turn), last = type(c.last) == "table" and c.last or {}, echo = type(c.echo) == "table" and word(c.echo.text, 300) and c.echo or nil, foul = tonumber(c.foul), mem = type(c.mem) == "table" and word(c.mem.kind, 12) and tonumber(c.mem.day) and {kind = c.mem.kind, day = whole(c.mem.day)} or nil}
  end
  return my
end

-- ---------------------------------------------------------------------------------------------------- the engine, the ranks, the school
local R = load(vh.read_file("round.lua"), "=round")()(vh, S, {name = "City careers", log = log, people = function() return cfg == nil or cfg.people end, cars = function() return cfg == nil or cfg.vehicle end})
swapped = function() R.stop("the other character") end
local J = {}
vh.store.delete("job_owed")                       -- until 1.0 a wage that was refused stood here as well as in my.owed, and was paid twice
for _, id in ipairs(ORDER) do
  J[id] = load(vh.read_file("job.lua"), "=job")()(vh, S, ID, {label = K[id].title, names = K[id].names, opens = OPENS, steps = STEPS, count = function() return my and my.career[id].done or 0 end})
end
local PLACES = J.postal.places("depots.txt")
local ADDRESSES = {}                              -- all of them: where a long drive can go
for _, list in pairs(PLACES) do for _, p in ipairs(list) do ADDRESSES[#ADDRESSES + 1] = p end end
local function place(kind, most)                  -- the nearest of a kind, beside its road; none in reach: a meeting point nearby
  local hit = J.postal.near(PLACES[kind], S.pos(S.me()), 0, most)[1]
  if hit then
    local at, road, r = J.postal.kerb(hit[1], 5, 120)
    return {x = at.x, y = at.y, z = at.z, r = r, open = not road or nil, name = hit[1].name}      -- open: too far away to know its road, R.go does it later
  end
  local at, r = R.spot(200, 400, 5)
  return {x = at.x, y = at.y, z = at.z, r = r, open = at.open, name = "the meeting point"}
end
local function busy()                             -- why nothing can begin now, as a row says it; nil: it can
  if S.free() then return end
  local p = S.me()
  if p and S.alive(p) and not vh.paused() then
    if vh.has("mission") and vh.mission() ~= false then return "Not during a mission" end
    if vh.native("PLAYER::GET_PLAYER_WANTED_LEVEL", p) ~= 0 then return "Not while the police are looking for you" end
  end
  return "Not now"
end
local function no(why) say((why:gsub("^%u", string.lower))) end      -- the same in a notice
local E = {ID = ID, say = say, log = log, save = save, my = function() return load_() end, place = place, day = function(what) log("%s, day %d", what, S.day()) end, busy = busy, no = no}
local school = load(vh.read_file("school.lua"), "=school")()(vh, S, R, E)

-- ---------------------------------------------------------------------------------------------------- may you do this work
local held                                        -- since when a shift waits, whether you were asked, and whether you were in hospital
local may, courses, coursesAt = {}, {}, -1e9      -- answers of the register; which courses Work knows of
local steady, steadyAt, tone = nil, -1e9, "relaxed"
local paper, paperAt = nil, -1e9
vh.on("may", function(_, v)
  local id = type(v) == "table" and type(v.id) == "string" and v.id:match("^" .. ID:gsub("%-", "%%-") .. "%.(%l+)$")
  if id and K[id] then may[id] = {ok = v.ok ~= false, why = word(v.why, 80), help = word(v.help, 160), at = vh.ticks()} end
end)
vh.on("courses", function(_, v)
  if type(v) ~= "table" or type(v.list) ~= "table" then return end
  courses, coursesAt = {}, vh.ticks()
  for _, c in ipairs(v.list) do if type(c) == "table" and c.id then courses[c.id] = true end end
end)
vh.on("job", function(_, v) if type(v) == "table" then steady, steadyAt = v, vh.ticks() end end)
vh.on("tone", function(_, v) if type(v) == "table" and type(v.value) == "string" then tone = v.value end end)
vh.on("licence", function(_, v) if type(v) == "table" then paper, paperAt = v, vh.ticks() end end)
local function works() return vh.ticks() - steadyAt < 60000 end      -- the part Work is there
local function askRegister() for _, id in ipairs(ORDER) do vh.emit("may_ask", {id = ID .. "." .. id, from = ID, what = K[id].title, need = K[id].need}) end end
local function ask() askRegister() vh.emit("course_ask", {}) end
vh.every(20000, function() if not vh.paused() then askRegister() end end)      -- as in job.lua: an answer older than 45 s counts for nothing
local body, bodyAt, bedAt = nil, -1e9, -1e9       -- how you are, every two seconds; when the hospital last had you
local BED = {lifting = true, dark = true, driving = true, arrived = true, waking = true}
vh.on("body", function(_, v) if type(v) == "table" then body, bodyAt = v, vh.ticks() end end)
vh.on("hospital_state", function(_, v)
  if type(v) ~= "table" or v.who ~= "player" then return end
  if BED[v.state] then bedAt = vh.ticks() if held then held.bed = true end
  elseif v.state == "over" or v.state == "treated" or v.state == "none" then bedAt = -1e9 end
end)
local other, otherAt = nil, 0                     -- another job runs ("job_on"), such as a small one of Work
vh.on("job_on", function(_, v) if type(v) == "table" and v.from ~= ID and type(v.from) == "string" then if v.on == true then other, otherAt = v.from, vh.ticks() elseif other == v.from then other = nil end end end)
local function elsewhere() return other ~= nil and vh.ticks() - otherAt < 3600000 end
local function against(id)                        -- what speaks against it, and what helps; nil: nothing
  local k = K[id]
  if may[id] and not may[id].ok and vh.ticks() - may[id].at < 45000 then return may[id].why or "Not with your record", may[id].help end
  if k.need.licence then
    local ok, why = J[id].may(k.need.licence)
    if not ok then return why, "Licence and wallet has a driving school" end
  end
  if k.heavy and vh.ticks() - paperAt < 60000 and type(paper.classes) == "table" and paper.classes.heavy and paper.classes.heavy ~= "valid" then return "You need the licence for lorries", "Licence and wallet has a driving school" end
  if k.course and vh.ticks() - coursesAt < 60000 and not courses[k.course] then return k.course == "guard" and "First the course as a guard" or "First the lorry course", "The job centre teaches it: Job board on your phone" end
  if works() and tone == "strict" and not (steady.has and steady.id == id) then return "Only with a contract", "Apply on the Job board on your phone" end
end

-- ---------------------------------------------------------------------------------------------------- money
local function put(what, sum)                     -- into the wallet, or into the account when that is full
  local ok, why = vh.cash_add(sum)
  if not ok then ok, why = J.postal.account.add(sum, what) end
  if ok then vh.emit("income", {from = ID, what = what, sum = sum, kind = "wage", t = S.minute()}) end
  return ok, why
end
local function book(what, sum)                    -- what both refuse is kept in my.owed, and only there: J.book would keep it, too
  sum = math.min(5000, whole(sum))
  if sum < 1 then return true, 0 end
  local paid = math.max(1, math.min(5000, S.wage(sum)))
  local ok, why = put(what, paid)
  if not ok then my.owed = math.min(50000, my.owed + paid) say("$" .. paid .. " are kept for you: " .. tostring(why)) end
  return ok, paid
end
local function fetch(loud)
  if not my or my.owed < 1 then if loud then say("no wages are kept for you") end return end
  local sum = math.min(5000, my.owed)
  local ok, why = put("wages kept for you", sum)
  if not ok then if loud then say("not paid: " .. tostring(why)) end return end
  my.owed = my.owed - sum
  save()
  say("$" .. sum .. " in wages, kept for you until now")
end
local function payOf(id, long) return math.floor(BASE[J[id].rank()] * K[id].by * (long and 4 / 3 or 1) * (1 + 0.03 * school.finished()) + 0.5) end
local function longTour(id) return cfg ~= nil and cfg.long and J[id].rank() >= 3 end

-- ---------------------------------------------------------------------------------------------------- the plan of a shift
local function plan(id, long)
  local k, m, rank = K[id], my.career[id], J[id].rank()
  local stops = k.count + (long and 2 or 0)
  local pool, old = {}, {}
  for _, v in ipairs(m.last) do old[v] = true end
  for _, s in ipairs(k.scenes) do if rank >= (s.rank or 1) then pool[#pool + 1] = {s.id, (old[s.id] and 10 or 0) + math.random()} end end
  table.sort(pool, function(a, b) return a[2] < b[2] end)      -- what did not come up last time goes first
  m.last = {pool[1][1], pool[2][1], pool[3][1]}
  m.turn = m.turn + 1
  local at = {[math.max(1, math.floor(stops * 0.25))] = {"scene", m.last[1]}, [math.floor(stops * 0.5 + 0.5)] = {"scene", m.last[2]}, [stops] = {"scene", m.last[3]}}
  local decide = math.max(1, math.floor(stops * 0.7 + 0.5))
  local out = {{"start"}}
  for i = 1, stops do
    out[#out + 1] = {"stop", k.cases and (m.turn * k.count + i - 1) % #k.cases + 1 or (m.turn + i - 1) % #k.stops + 1}
    if at[i] then out[#out + 1] = at[i] end
    if i == decide then out[#out + 1] = {"choice", k.choices[(m.turn - 1) % #k.choices + 1].id} end
  end
  out[#out + 1] = {"back"}
  return out
end
local function named(list, id) for _, v in ipairs(list) do if v.id == id then return v end end end

-- ---------------------------------------------------------------------------------------------------- what a step is
local function act(c, a) R.act(a[1], a[2], a[3] * (J[c.data.id].rank() >= 5 and 0.5 or 1)) end
local function follow(c, what, near)              -- what an answer makes you do
  if not what then return end
  if what[1] == "act" then act(c, {what[2], what[3], what[4]})
  elseif what[1] == "wait" then act(c, {what[2], "wait", what[3]})
  elseif what[1] == "walk" then
    local at = R.beside(near, near.r or 0, what[2] * (math.random(2) == 1 and 1 or -1), 0)
    R.go(at, what[3], {radius = 5, foot = true, colour = "orange"})
    R.key(at, what[4], 5)
  end
end
local function choose(c, s, q, near)              -- somebody says something, you answer, and something comes of it -> the option
  local options = {}
  for i, v in ipairs(s.options) do options[i] = {id = tostring(i), text = v[1]} end
  local a = R.ask{name = s.who, text = s.text, ped = q and q.ped, options = options, seconds = 90}
  local v = s.options[tonumber(a) or 0]
  if not v then return nil end
  R.tell(s.who, v[3], q and q.ped)
  follow(c, v[4], near)
  if v.tip then c.data.tips = c.data.tips + (c.data.foul and v.tip // 2 or v.tip) end      -- nobody likes to give something to somebody that filthy
  return v
end
local STEP = {}
local FOUL = 10                                   -- days until a remark is forgotten
local function fit(c, ped)                        -- how you stand there; false: sent home
  local b = cfg.notice and vh.ticks() - bodyAt < 30000 and body
  if not b then return true end
  local id = c.data.id
  local m, drunk, blood, look = my.career[id], tonumber(b.drunk) or 0, tonumber(b.blood) or 0, tonumber(b.look) or 100
  if drunk >= 40 then
    log("%s: drunk %d, sent home", id, drunk)
    R.tell(K[id].boss, "Stop. I can smell it from here. Give me the key and go home. We talk about it tomorrow.", ped)
    c.sent = "drunk"
    return false
  end
  if blood < 40 and look >= 35 then return true end
  if c.data.foul then return true end             -- said already in this shift: reporting for work is played again after a mission, a death or a load
  local again = m.foul and S.day() - m.foul >= 0 and S.day() - m.foul < FOUL
  local what = blood >= 40 and "blood on your clothes" or "filthy at work"
  log("%s: blood %d, look %d, %s", id, blood, look, again and "again" or "a remark")
  R.tell(K[id].boss, again and "I told you once. People ring me about how you look. This goes into your file." or blood >= 40 and "Is that blood? I do not ask whose. Keep your jacket closed, and come clean tomorrow." or "Did you sleep in a ditch? People open the door to you. Wash before you come tomorrow.", ped)
  c.data.foul = true
  m.foul = not again and S.day() or nil
  vh.emit("job_trouble", {from = ID, id = id, what = what .. (again and ", for the second time" or ""), grade = again and 1 or 0})
  save()
  return true
end
local function depot(c, key)
  local d, k = c.data.depot, K[c.data.id]
  local q = R.go(d, d.name, {radius = 9, foot = true, meet = {model = nil, at = R.beside(d, d.r, 3, 1), heading = d.r, pose = "clipboard", name = k.boss}})
  R.key(d, key, 5)
  return q
end
-- The last shift is not forgotten: the boss begins with it, and a word you give is a word at the end of the day. In testing: not yet seen in the game.
-- kind of the last shift -> what they say (%s: yesterday, or the last time), then two answers, true for one that is a promise
local REMEMBERS = 10
local THEN = {
  best = {"Somebody rang about you %s, to say thank you. That happens twice a year. Coffee is on me."},
  good = {"No complaints about %s. The same again today, please."},
  poor = {"About %s: that was not much, and I covered for you. What do I get today?", {"My best. You have my word", true}, {"The same as always", false}},
  drunk = {"You smell of soap today, that is a start. I had to send you home %s. Does that happen again?", {"Never again. You have my word", true}, {"I had a bad day", false}},
  arrested = {"They took you away in the middle of the round %s. Is that settled?", {"It is settled", false}, {"I would rather not talk about it", false}},
  licence = {"You have your licence back, I hear. I had to fetch the vehicle myself %s. Drive as if I sat beside you."},
  left = {"You walked off in the middle %s, and somebody else did it in the dark. What do I tell them?", {"That I make it good today. You have my word", true}, {"That I had my reasons", false}},
}
local function remember(m, kind) m.mem = cfg.memory ~= false and THEN[kind] and {kind = kind, day = S.day()} or nil end
local function lastTime(c, ped)                   -- true when something was said about it
  local id = c.data.id
  local m = my.career[id]
  local v = m.mem
  m.mem = nil
  local days = v and S.day() - v.day
  if not v or cfg.memory == false or not THEN[v.kind] or days < 0 or days > REMEMBERS then return false end
  local t = THEN[v.kind]
  local text = t[1]:format(days <= 1 and "yesterday" or "the last time")
  if days == 0 then text = t[1]:format("the last time") end
  log("%s: remembers %s, %d days ago", id, v.kind, days)
  if not t[2] then R.tell(K[id].boss, text, ped) return true end
  local a = R.ask{name = K[id].boss, text = text, ped = ped, seconds = 60, options = {{id = "1", text = t[2][1]}, {id = "2", text = t[3][1]}}}
  local said = t[1 + (tonumber(a) or 2)]
  if a and said[2] then
    c.data.word = true
    R.tell(K[id].boss, "Good. I remember such things.", ped)
  else R.tell(K[id].boss, v.kind == "arrested" and "Then we do not talk about it either." or "Hm. Then show me something today.", ped) end
  return true
end
function STEP.start(c)
  local id = c.data.id
  local k, m = K[id], my.career[id]
  local q = depot(c, "Report for work")
  local ped = q and q.ped
  if not fit(c, ped) then return 0 end
  if c.data.foul or m.echo and m.mem and not (THEN[m.mem.kind] or {})[2] then m.mem = nil end      -- not two sermons, and the news of your decision comes before praise
  if m.echo then                                  -- what became of your decision last time
    local e = m.echo
    R.tell(k.boss, e.text, ped)
    m.echo = nil                                  -- only now: interrupted while they speak, it is said again when you go on, and nothing of it is lost
    if whole(e.tip) > 0 then c.data.tips = c.data.tips + whole(e.tip) end
    if e.trouble then
      if whole(e.back) > 0 then
        local sum = math.min(whole(e.back), whole(vh.cash()))
        if sum > 0 and vh.cash_take(sum) then vh.emit("expense", {from = ID, what = e.trouble, sum = sum, kind = "law"}) else sum = 0 end
        c.data.debt = c.data.debt + whole(e.back) - sum      -- the rest comes off today's wage
      end
      log("found out: %s", e.trouble)
      vh.emit("job_trouble", {from = ID, id = id, what = e.trouble, grade = whole(e.grade)})
    end
    save()
  end
  if not lastTime(c, ped) then R.tell(k.boss, m.done + m.bad == 0 and k.hello or m.done % 2 == 0 and "There you are. You know how it goes. Look twice, and come back in one piece." or "The usual today, and one or two surprises. There always are.", ped) end
  R.key(c.data.depot, k.load[1], 5)
  for _, a in ipairs(k.load[2]) do act(c, a) end
  if k.car and not S.car(S.me()) then
    local road, h = vh.road_near({x = c.data.depot.x, y = c.data.depot.y, z = c.data.depot.z})
    local car, why
    if road then car, why = R.car(k.car, road, math.rad(h or 0)) end
    log("a vehicle: %s", car and "stands there" or tostring(why or "no road"))
    say(car and "your vehicle stands beside the road" or "no vehicle is free today. Take your own")
  end
  if q then R.bye(q) end
  return 1
end
function STEP.stop(c, e)
  local k = K[c.data.id]
  R.fresh()
  if k.cases then return STEP.serve(c, k.cases[e[2]] or k.cases[1]) end
  local s = k.stops[e[2]] or k.stops[1]
  local at, r = R.spot(k.from, k.to, 5, k.foot and c.data.depot or nil, ADDRESSES)
  local things
  if s.things then things = {} for i, model in ipairs(s.things) do things[i] = {model = model, at = R.beside(at, r, i * 0.9 - 1.5, 1.4), heading = r} end end
  local _, set = R.go(at, s[1], {radius = 8, foot = true, things = things})
  local score = 1
  if k.careful and c.hurt > 0.04 then             -- the load does not like walls
    score = c.hurt > 0.15 and 0.3 or 0.6
    log("the load was damaged: %.2f", c.hurt)
    say("something in the back is broken. They will take it off")
  end
  R.key(at, s[2], 4)
  for _, a in ipairs(s[3]) do act(c, a) end
  if set then R.strike(set) end
  return score
end
function STEP.serve(c, p)                         -- a paper: is it them? p = name, what, what the sheet says, three answers, whether it is them
  local at, r = R.spot(K.server.from, K.server.to, 5)
  local q = R.go(at, "Paper for " .. p[1], {radius = 8, foot = true, meet = {at = R.beside(at, r, 1, 2.5), heading = r + math.pi / 2, pose = "arms", name = "Somebody at the door"}})
  local ped = q and q.ped
  R.key(at, "Knock", 4)
  R.ask{name = "Your sheet", text = string.format("%s, %s. %s", p[1], p[2], p[3]), seconds = 30, options = {"Put it away"}}
  local said, asked, given = p[4], {}, nil
  while given == nil do
    local options = {}
    if not asked.name then options[#options + 1] = {id = "name", text = "And what is your name?"} end
    if not asked.clue then options[#options + 1] = {id = "clue", text = "Ask about what the sheet says"} end
    options[#options + 1] = {id = "give", text = "This is for you. You have been served"}
    options[#options + 1] = {id = "leave", text = "Sorry, wrong person"}
    local a = R.ask{name = "Somebody at the door", text = said, ped = ped, options = options, seconds = 90}
    if a == "name" then asked.name, said = true, p[5] elseif a == "clue" then asked.clue, said = true, p[6] else given = a == "give" end
  end
  local score
  if given then
    score = p[7] and 1 or 0.1
    R.tell("Somebody at the door", p[7] and "A long look at the paper. \"All right. You have found me.\"" or "\"But that is not my name.\" The paper is worth nothing now.", ped)
  elseif p[7] then score = 0.3 R.tell("Somebody at the door", "The door closes. Behind it, somebody laughs.", ped)
  else
    local next_ = R.beside(at, at.r, 45, 0)
    R.go(next_, "The right door", {radius = 5, foot = true, colour = "orange"})
    R.key(next_, "Hand over the paper", 5)
    score = 1
  end
  act(c, {"Write down when and where", "notes", 8})
  if q then R.bye(q) end
  log("served: %s, %s, %.1f", p[1], given and "handed over" or "not handed over", score)
  return score
end
local function scene(c, s)
  local here = S.pos(S.me())
  local road, h = vh.road_near({x = here.x, y = here.y, z = here.z})
  local r = math.rad(h or 0)
  road = road and S.far(road, here) < 60 and road or here
  local at
  for _, d in ipairs({55, -55, 40, -40}) do at = R.beside(road, r, d, 5) if not S.seen(at) then break end end      -- out of sight, so that somebody can come
  at.r = r
  local q = not S.seen(at) and R.meet({at = at, heading = r, pose = "wait", name = s.who}) or nil
  R.go(at, s.who, {radius = 6, foot = true, colour = "orange"})
  local v = choose(c, s, q, at)
  if q then R.bye(q) end
  return v
end
function STEP.scene(c, e)
  local s = named(K[c.data.id].scenes, e[2])
  local v = s and scene(c, s)
  log("came up: %s, %s", e[2], v and v[2] or "no answer")
  return v and v[2] or 0.4                        -- you said nothing: that is an answer, too
end
function STEP.choice(c, e)
  local id = c.data.id
  local s = named(K[id].choices, e[2])
  local v = s and scene(c, s)
  if not v then return 0.4 end
  if v.gain and vh.cash_add(v.gain) then vh.emit("income", {from = ID, what = s.who, sum = v.gain, kind = "dirty"}) end
  local out = v.chance and math.random(100) <= v.chance      -- decided now, told at the next shift: a load does not change it
  local t = out and v.found or v.fine
  my.career[id].echo = t and {text = t[1], trouble = out and t.trouble or nil, back = out and t.back or nil, tip = t.tip, grade = out and t.grade or nil} or nil
  log("decided: %s, %s%s", e[2], v[1], out and ", and it comes out" or "")
  return v[2]
end
function STEP.back(c)
  local k = K[c.data.id]
  local q = depot(c, k.back)
  act(c, {"Fill in the day's sheet", "clipboard", 6})
  local avg = c.average()
  R.tell(k.boss, avg >= 0.85 and "Not one complaint. You can come again tomorrow." or avg >= 0.6 and "Good. One or two things we talk about another day." or "That was not much. Go home, sleep, and do better.", q and q.ped)
  if c.data.word and not c.data.heard then        -- the word you gave in the morning
    local kept = avg >= 0.7
    c.data.heard = true                            -- said once, also when something comes in between and this step is played again
    log("the word was %s: %.2f", kept and "kept" or "not kept", avg)
    if kept then c.data.tips = c.data.tips + 40 else vh.emit("job_trouble", {from = ID, id = c.data.id, what = "a word that was not kept", grade = 0}) end
    R.tell(k.boss, kept and "You gave me your word this morning, and you kept it. There is a little more in the envelope." or "You gave me your word this morning. I would have liked to believe it.", q and q.ped)
  end
  return 1
end

-- ---------------------------------------------------------------------------------------------------- a shift
local function average(d)                         -- over the stops, scenes and the decision; from rank 4 the worst one is overlooked
  local list = {}
  for _, v in ipairs(d.marks) do if tonumber(v) then list[#list + 1] = tonumber(v) end end
  if #list == 0 then return 0 end
  table.sort(list)
  if J[d.id].rank() >= 4 and #list > 3 then table.remove(list, 1) end
  local sum = 0
  for _, v in ipairs(list) do sum = sum + v end
  return sum / #list
end
local function over(d, sum, good, stars, since, why)      -- to Work and the others, with the reason when it went wrong
  vh.emit("job_over", {from = ID, id = d.id, title = K[d.id].title, pay = sum, good = good, stars = stars, minutes = math.floor((vh.ticks() - since) / 60000 + 0.5), why = why})
end
local function settle(d, share, why)              -- pays for what was done
  local avg, id = average(d), d.id
  local m, before = my.career[id], J[id].rank()
  local good, stars = share >= 0.8 and avg >= 0.5, clamp(1 + whole(avg * 4 + 0.5), 1, 5)
  local sum = math.max(0, whole(payOf(id, d.long) * share * (0.7 + 0.3 * avg)) + d.tips - d.debt)
  my.run = nil
  local ok, paid = book(K[id].title, sum)
  if good then m.done = m.done + 1 elseif why ~= "cut short" then m.bad = m.bad + 1 end      -- something came in between: nobody holds it against you
  if why == "licence" then remember(m, why) elseif share >= 0.8 then remember(m, stars == 5 and "best" or good and "good" or "poor") end
  m.sum = math.min(1e9, m.sum + paid)
  save()
  log("%s: over, %.0f%% done, %.2f, %d stars, $%d, %d min", id, share * 100, avg, stars, paid, whole(d.minutes))
  vh.note{kind = "receipt", title = K[id].title, text = string.format("%d of 5 stars. %s", stars, K[id].firm), amount = paid > 0 and ok and "+ $" .. paid or nil, seconds = 10}
  over(d, paid, good, stars, vh.ticks() - whole(d.minutes * 60000), not good and why or nil)
  J[id].grown(before)
end
local function ended(c, why)
  local d = c.data
  why = c.sent or why
  if d.who ~= who and S.me() then load_() end
  vh.emit("job_on", {from = ID, id = d.id, on = false})
  d.minutes = d.minutes + (vh.ticks() - c.since) / 60000
  if not why then return settle(d, 1) end
  log("%s: interrupted at step %d of %d: %s", d.id, d.at, #d.plan, why)
  if why == "licence" and d.who == who then       -- paid as far as you came
    settle(d, clamp((d.at - 1) / #d.plan, 0, 1), why)
    return vh.call{name = K[d.id].boss, text = "They rang me about your licence. Leave the vehicle, somebody fetches it. Come back when you have your licence.", yes = "I understand", no = "I will sort it out", seconds = 20}
  end
  if why == "stopped" or why == "never came" or why == "arrested" or why == "drunk" then
    local m = c.mine.career[d.id]
    m.bad, c.mine.run = m.bad + 1, nil
    remember(m, why == "stopped" and "left" or why)
    vh.store.set("who_" .. d.who, c.mine)
    if why ~= "stopped" then say(why == "drunk" and "sent home. No pay today" or why == "arrested" and "you were arrested. Your firm sends somebody else" or "you never came. Your firm sends somebody else") end
    return over(d, 0, false, 0, c.since, why ~= "stopped" and why or nil)
  end
  c.mine.run = d                                  -- a mission, a death, a load: it waits for you
  vh.store.set("who_" .. d.who, c.mine)
  held = {at = vh.ticks(), bed = vh.ticks() - bedAt < 600000 or nil}
end
local function play(d)
  held = nil
  local c = {title = K[d.id].title, data = d, mine = my}
  c.average = function() return average(d) end
  local started = R.start(c, function()
    while d.at <= #d.plan do
      local e = d.plan[d.at]
      local score = STEP[e[1]] and STEP[e[1]](c, e) or 1
      if c.sent then return end
      if e[1] ~= "start" and e[1] ~= "back" then d.marks[#d.marks + 1] = score end
      d.at = d.at + 1
      my.run = d
      save()
    end
  end, ended)
  if started then vh.emit("job_on", {from = ID, id = d.id, on = true}) end
  return started
end
local starting = false
local function start(id)
  if not load_() or not K[id] then return end
  if R.now() then return say("one thing after the other") end
  if my.run then return say("your last shift waits: go on with it first") end
  if elsewhere() then return say("first finish the job you are doing") end
  local wait = busy()
  if wait then return no(wait) end
  if starting then return end                     -- pressed twice: the first one is being answered
  starting = true
  ask()
  vh.after(700, function()                        -- the register and Work have answered by now
    starting = false
    if not load_() then return end
    if R.now() then return say("one thing after the other") end      -- something came in between: until 2026-12-26 nothing was said then
    if my.run then return say("your last shift waits: go on with it first") end
    wait = busy()
    if wait then return no(wait) end
    local why, help = against(id)
    if why then return say(why .. (help and ". " .. help or "")) end
    local k = K[id]
    local long = longTour(id)
    local d = {id = id, who = who, plan = plan(id, long), at = 1, marks = {}, tips = 0, debt = 0, day = S.day(), minutes = 0, long = long or nil, depot = place(k.place, 2500)}
    my.run = d
    save()
    log("%s: a shift begins at %s, %d steps", id, d.depot.name, #d.plan)
    say(k.title .. ": report for work at " .. d.depot.name)
    play(d)
  end)
end
local function goOn()
  if not load_() or R.now() then return end
  if not my.run then return say("no shift waits for you") end
  if elsewhere() then return say("first finish the job you are doing") end
  local wait = busy()
  if wait then return no(wait) end
  log("%s: goes on at step %d of %d", my.run.id, my.run.at, #my.run.plan)
  my.run.day = S.day()
  play(my.run)
end
local function stop()
  if R.stop("stopped") then return end
  if load_() and my.run then
    local d = my.run
    settle(d, clamp((d.at - 1) / #d.plan, 0, 1), "cut short")      -- it was a mission, a hospital or a load that stopped it
    return say("the shift is over. You are paid for what you did")
  end
  say("you are not working")
end
local function offerOf(id)
  local why = (R.now() or elsewhere()) and "You are working already" or my.run and "Your last shift waits" or against(id) or busy()
  local long = longTour(id)
  return {id = id, title = K[id].title, pay = payOf(id, long), minutes = long and 26 or 20, place = K[id].firm, need = K[id].about:sub(1, 90), ok = why == nil, why = why}
end
for _, id in ipairs(ORDER) do
  J[id].offers(function() return load_() and {offerOf(id)} or {} end)
end
J.postal.take(function(id) if my and my.run then goOn() else start(id) end end)
vh.on("job_ask", ask)

-- ---------------------------------------------------------------------------------------------------- every two seconds
vh.every(2000, function()
  if not load_() then return end
  local c = R.now()
  if c and c.data and K[c.data.id] and K[c.data.id].need.licence and not J[c.data.id].may(K[c.data.id].need.licence) then return R.stop("licence") end
  if my.owed > 0 and vh.ticks() % 10000 < 2000 and not (vh.has("mission") and vh.mission()) then fetch(false) end
  if not my.run or R.now() then return end
  if S.day() > my.run.day + 1 then                -- nobody waits for ever, and nobody holds it against you
    local d = my.run
    log("%s: not gone on with, settled", d.id)
    settle(d, clamp((d.at - 1) / #d.plan, 0, 1), "cut short")
    return say("your half shift is settled. You are paid for what you did")
  end
  held = held or {at = vh.ticks()}
  if held.asked or not cfg.resume then return end
  if not S.free() or elsewhere() or vh.ticks() - bedAt < 600000 then held.at = vh.ticks() return end
  if vh.ticks() - held.at < 8000 then return end
  held.asked = true
  vh.call{name = K[my.run.id].boss, text = string.format(held.bed and "I heard about the hospital. Are you all right? %d of %d is done. Will you go on, or do you rest?" or "You were away. %d of %d is done. Will you go on with the shift?", my.run.at - 1, #my.run.plan), yes = "I go on", no = held.bed and "I rest" or "Later", seconds = 20, on_answer = function(a) if a == "yes" then goOn() end end}
end)
vh.after(1500, function() vh.emit("tone_ask", {}) ask() end)
vh.on("player_spawned", function() starting = false held, other = nil, nil load_() end)
vh.on_stop(save)

-- ---------------------------------------------------------------------------------------------------- on the phone
local function doing()
  local c = R.now()
  if c then return c.title .. (c.data and string.format(", %d of %d", c.data.at, #c.data.plan) or "") end
  return my and my.run and K[my.run.id].title .. ", interrupted" or "nothing"
end
vh.on("contacts_ask", function()
  if not load_() then return end
  local acts = {}
  if my.run and not R.now() then acts[1] = {act = "on", text = "Go on with my shift"} end
  for i, s in ipairs(school.SUBJECTS) do if school.got(s) < 3 and #acts < 3 then acts[#acts + 1] = {act = "school:" .. i, text = "Lesson: " .. s.name, right = school.got(s) .. " of 3", why = school.why(s)} end end
  acts[#acts + 1] = {act = "help:1", text = "I want to help at the food bank"}
  vh.emit("contacts", {from = ID, list = {{id = "office", name = "Evening school", sub = "Lessons, and helping hands", say = "Ask, that is what we are here for.", acts = acts}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID or not load_() then return end
  local act, i = tostring(v.act):match("^(%l+):?(%d*)$")
  if act == "on" then goOn() elseif act == "school" then school.lesson(tonumber(i)) elseif act == "help" then school.help(tonumber(i)) end
end)
vh.on("day_ask", function() if my and R.now() then vh.emit("day_line", {from = "City careers", text = doing()}) end end)

-- ---------------------------------------------------------------------------------------------------- in the menu
page:section("Your shift")
page:status("Doing now", doing)
page:action("Go on with the shift", goOn)
page:help("After a mission, a death or a load your shift waits for you, until the end of the next day.")
page:action("End the shift", stop)
page:help("While you work it is broken off: no pay, and your name suffers. A shift that was interrupted is paid as far as you came.")
page:status("Wages kept for you", function() return my and "$" .. my.owed or "-" end)
page:action("Fetch the wages", function() vh.after(0, function() if load_() then fetch(true) end end) end)
page:help("Wages your wallet had no room for. They come by themselves when there is room.")
page:section("Careers")
for _, id in ipairs(ORDER) do
  page:action(K[id].title, function() start(id) end)
  page:help(K[id].about)
  page:status(K[id].title .. ": where you stand", function()
    if not my then return "-" end
    return against(id) or J[id].rankText() .. ", $" .. payOf(id, longTour(id))
  end)
end
page:status("All careers so far", function()      -- counted since the first shift, and shown nowhere until 2026-12-26
  local well, bad, sum = 0, 0, 0
  for _, id in ipairs(ORDER) do local m = my and my.career[id] if m then well, bad, sum = well + m.done, bad + m.bad, sum + m.sum end end
  if well + bad == 0 then return "no shift yet" end
  return string.format("%d shifts, %d of them not well, $%d earned", well + bad, bad, sum)
end)
page:section("Evening school")
for i, s in ipairs(school.SUBJECTS) do
  page:action(s.name, function() if load_() then school.lesson(i) end end)
  page:help("Three lessons, one an evening, between six and ten. Finished, every career pays three percent more.")
  page:status(s.name .. ": lessons", function() return my and school.got(s) .. " of 3" or "-" end)
end
page:section("Helping")
for i, k in ipairs(school.KIND) do page:action(k.name, function() if load_() then school.help(i) end end) end
page:help("No money. After three times they speak up for you, also before a judge and for a pardon. With City rhythm on, it takes this over.")
cfg = page:settings({
  {id = "vehicle", label = "Your firm puts a vehicle there (in testing)", section = "Settings", default = true, help = "For the post, the bins and the freight. Needs experimental spawning. Off, or when there is no room: you take your own."},
  {id = "people", label = "People stand at the places (in testing)", default = true, help = "At most three at a time. Off, or when nobody can come: a voice behind the door."},
  {id = "long", label = "Long tours", default = false, help = "From rank 3: two more stops for a third more pay."},
  {id = "notice", label = "Your boss notices how you come to work (in testing)", default = true, help = "Drunk: sent home. Filthy or bloody: a remark and half the tips, the second time it goes into your file. With Needs."},
  {id = "memory", label = "Your boss remembers the last shift (in testing)", default = true, help = "Good or bad, it is the first thing you hear. Give your word, and you are asked about it in the evening."},
  {id = "resume", label = "Your boss asks whether you go on", default = true, help = "Once, after something came in between. Off: the row above."},
})
