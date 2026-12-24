-- Street life: small things happen to people around you, and the street remembers what you do. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing.
--   events      a purse snatcher, a street fight, a mugger, a lost wallet, somebody who fainted, a lost tourist, a hungry stranger.
--               Only people who are already in the street; nothing is spawned. Never on its own while you are wanted.
--               Eight more in more.lua: a musician, a runaway dog (the only one that is made), somebody drunk, somebody confused,
--               a quarrel, a fake charity, a proposal, an open car with the key in it.
--   reputation  0 to 100, one for each part of town (areas.lua): only what was seen counts, and word gets round to the parts next
--               door a game day later. Help raises it, looking away does not hurt, crimes and dirty choices lower it. A good name pays better
--               and passers-by step in when you are mugged; with a bad one muggers come more often. A series of good deeds pays more.
--   gangs       nine gangs, told by the model names of their people. Each keeps its own opinion of you, 0 to 100: hurt one of
--               them and it drops, presents and parcels raise it. Hostile ones attack you where you meet them, friends step
--               in when somebody fights you there. Where they were seen last goes to Map markers.
--   looks       dirty or bloody (Needs, event "body"): less pay, and people make way for blood
--   choices     a panel asks: hand the mugger the money, give the stranger a meal, keep the wallet
--   coming back whom you helped or caught looks for you a day or two later (back.lua, with stage.lua)
--   ranks       jobs for a gang and a rank there, and two gangs that clash (ranks.lua): two switches, both off when you start
-- Rewards go through the game's own pay-in (vh.cash_add). Events to other mods: "reputation" {value}, "area_name" {area, value,
-- known}, "deed", "offence", "income", "event_running" {id}; from other mods: "deed" {points, seen, area}. Traffic events are in
-- City traffic.

local ID = "street-life"
local ALL = {                                    -- id, name, what to do
  {"snatch", "Purse snatchers", "Catch them on foot. An officer nearby takes them, and it pays more."},
  {"fight", "Street fights", "Aim at a fighter, or stand between them for 3 s."},
  {"mugger", "Muggers", "Aim at them before they reach you, say yes when they ask for the money, or lose it."},
  {"wallet", "Lost wallets", "Fetch it at the marker and bring it back. Or keep the money when you are asked."},
  {"faint", "Somebody fainted", "Stand by them for 6 s."},
  {"tourist", "Lost tourists", "Let them follow you to the marker, on foot."},
  {"hungry", "Hungry strangers", "Buy them a meal for $15 when they ask. It does not pay, but the street sees it."},
  {"parcel", "Parcels for a gang", "One of them asks you to take a parcel to the marker in time. It pays, and the gang remembers. Only near gang people."},
  {"music", "Street musicians", "Go to them: put $10 in the hat, dance along for 8 s, or take the hat."},
  {"dog", "Runaway dogs", "Stand by the dog at the marker for 2 s, it follows you. Bring it back, for thanks or for $100."},
  {"drunk", "Drunks without a way home", "Pay a cab, walk them home, or take the wallet."},
  {"lost", "Confused old people", "Call the family and wait 15 s, walk them home, or point to a bus stop."},
  {"quarrel", "Neighbours' quarrels", "Two shout at each other. Find something fair, take a side, or take their money."},
  {"charity", "Fake charity collectors", "Give $20, ask for the papers and catch them on foot, or take half."},
  {"proposal", "Proposals", "Take the picture from 3 to 8 m, or spoil it."},
  {"key", "Open cars with the key in", "Look for the owner, shut the car, or drive off in it."},
}
local JOBS = {                                   -- for a gang, with "Ranks in the gangs" on
  {"guard", "Stand guard", "Stay within 12 m of the marker for 60 s."},
  {"drive", "Drive one of them", "Stop beside them in a car, they get in. Then to the marker."},
  {"warn", "Carry a warning", "Talk to the marked person: pass it on, or let them go."},
}
local KNOCKED = 0x3F800000                       -- the bits of 1.0: the native table calls this cell an int, the menu passes 1.0
local cfg = {every = 3, limit = 90, pay = 100, events = true}   -- the page's settings, filled below
local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z; return math.sqrt(dx * dx + dy * dy + dz * dz) end
local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) end
local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function carOf(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) or nil end
-- The game's IS_PED_ON_FOOT also says no of somebody who only means to get into a car (2026-12-22), so a no alone does not count.
local function onFoot(p) return n("PED::IS_PED_ON_FOOT", p) or not (carOf(p) or n("PED::IS_PED_SWIMMING", p) or n("PED::IS_PED_CLIMBING", p)) end
local function wanted(p) return n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) > 0 end
local function money(low, high) return math.random(low, high) end
local S = load(vh.read_file("stage.lua"), "=stage-street")()(vh, ID)
local function stolen(sum) vh.emit("untaxed", {amount = -sum, what = "stolen"}); vh.emit("expense", {from = ID, what = "stolen from you", sum = sum, kind = "lost", free = true}) end      -- no purchase: no sales tax on it
local function income(what, sum, kind) vh.emit("income", {from = ID, what = what, sum = sum, kind = kind}) end      -- every dollar we pay you

local copModel = {}                              -- model key -> is it a police model
local function isCop(p)
  local key = vh.model_key(p)
  if key == nil then return false end
  if copModel[key] == nil then
    local name = string.lower(vh.model_name(key) or "")
    copModel[key] = not name:find("dispatch") and (name:find("police") ~= nil or name:find("copsc") ~= nil or name:find("mmcops") ~= nil)
  end
  return copModel[key]
end

local name = vh.store.get("name", {value = 50, streak = 0, best = 0})
local TITLES = {{85, "Loved"}, {65, "Respected"}, {40, "Unknown"}, {20, "Disliked"}, {0, "Feared"}}
local function title() for _, t in ipairs(TITLES) do if name.value >= t[1] then return t[2] end end end
local looks = {look = 100, blood = 0, at = -99999}  -- from Needs
vh.on("body", function(_, v) if type(v) == "table" then looks = {look = tonumber(v.look) or 100, blood = tonumber(v.blood) or 0, at = vh.ticks()} end end)
local function lookNow() return cfg.looks and vh.ticks() - looks.at < 6000 and looks.look or 100 end
local function bonus()                           -- with Reputation off: as for a stranger
  local value, streak = cfg.reputation and name.value or 50, cfg.reputation and name.streak or 0
  return (lookNow() < 45 and 0.75 or 1) * (0.7 + value * 0.006) * (1 + math.min(streak, 10) * 0.05)
end
local nameBefore = name.value
local areas = load(vh.read_file("areas.lua"), "=street-areas")()({vh = vh, S = S, name = function() return name end,
  before = function(v) if v then nameBefore = v end return nameBefore end})
local function tellName()                        -- the same number twice: older mods hear "reputation"
  local value = cfg.reputation and name.value or 50
  vh.emit("reputation", {value = value})
  vh.emit("area_name", {area = areas.here(), value = value, known = cfg.reputation and areas.known() or false})
end
local function saveName() areas.changed(); vh.store.set("name", name); tellName() end
-- Honest work of the other built-in mods is seen, too (City jobs, Police duty, Courier, Taxi). One that tells of the same thing with
-- a deed of its own within a second counts once.
local HONEST = {city_job_done = {3, "city-jobs"}, police_arrest = {2, "police-duty"}, courier_delivered = {1, "courier"}, taxi_boarded = {1, "taxi"}}
local ownDeed, honestAt = {}, {}                 -- folder of that mod -> when
vh.on("deed", function(_, v)                     -- also from this mod itself
  local points = type(v) == "table" and tonumber(v.points) or 0
  if points == 0 or not cfg.reputation then return end
  if type(v.from) == "string" then
    ownDeed[v.from] = vh.ticks()
    if vh.ticks() - (honestAt[v.from] or -1e9) < 1000 then honestAt[v.from] = nil return end
  end
  if not areas.deed(points, v.area, v.seen) then return end      -- nobody saw it, or it was in another part of town
  local was = title()
  name.value = math.max(0, math.min(100, name.value + points))
  name.streak = points > 0 and name.streak + 1 or 0
  name.best = math.max(name.best, name.streak)
  saveName()
  if title() ~= was then vh.notify("The street calls you " .. title():lower() .. " now") end
end)
-- The talk menu (PEOPLE > Nearby): what you do to a person the first time is seen by others.
vh.on("talked", function(_, v)
  local points = type(v) == "table" and v.first and ({give = 1, insult = -1, threaten = -3})[v.what]
  if points then S.deed(v.what, {points = points, seen = "witness"}) end
end)
for event, h in pairs(HONEST) do
  vh.on(event, function()
    if vh.ticks() - (ownDeed[h[2]] or -1e9) < 1000 then return end
    honestAt[h[2]] = vh.ticks()
    vh.emit("deed", {points = h[1]})
  end)
end
vh.on("day_ask", function(_, v)                   -- the morning report of Home and sleep; peek: only a look at it
  if not cfg.reputation then return end
  local by = name.value - nameBefore
  if not (type(v) == "table" and v.peek) then nameBefore = name.value end
  vh.emit("day_line", {from = "Street", text = string.format("%s, %d of 100%s", title():lower(), name.value, by ~= 0 and string.format(" (%+d)", by) or "")})
end)
vh.on("wanted_changed", function(_, v)
  if type(v) == "table" and (v.level or 0) > (v.was or 0) then S.deed("wanted", {points = -3 * (v.level - (v.was or 0)), seen = "officer"}) end
end)
vh.every(5000, function()
  local was = areas.here()
  areas.look()
  if areas.here() ~= was then vh.store.set("name", name) end
  tellName()
end)
local function first(order)                      -- a bad name: more often than not a mugger comes first
  if cfg.reputation and name.value < 25 and cfg.ev_mugger and #order > 1 and math.random(100) <= 40 then table.insert(order, 1, "mugger") end
end

-- ---------------------------------------------------------------------------------------------------- an event and its people
local ev, nextAt, menuOpen = nil, 0, false
local stats = vh.store.get("events", {})
stats.done, stats.earned, stats.missed = stats.done or 0, stats.earned or 0, stats.missed or 0
stats.kinds = type(stats.kinds) == "table" and stats.kinds or {}
local KINDS, STEP = {}, {}                       -- how an event starts (false: nobody suitable), and what it does each frame
local otherAt = -99999                           -- another mod's event is on: one at a time
vh.on("event_running", function(_, v) if type(v) == "table" and v.id ~= ID then otherAt = vh.ticks() end end)
local function schedule() nextAt = vh.ticks() + math.floor(cfg.every * 60000 * (0.7 + math.random() * 0.6)) end
local function hold(p)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
  n("PED::SET_PED_KEEP_TASK", p, true)
end
local function voice(p, what) if p and vh.has("say") and alive(p) then vh.say(p, what) end end    -- the game's own street lines
local function release(p)
  if not alive(p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  n("PED::SET_PED_KEEP_TASK", p, false)
  if carOf(p) then return end   -- somebody at the wheel just drives on
  n("TASK::CLEAR_PED_TASKS", p, false, false)
  n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
end
local function flee(p, from)                     -- runs off, and is let go a while later
  for i, q in ipairs(ev.people) do if q == p then table.remove(ev.people, i); break end end
  n("TASK::TASK_FLEE_PED", p, from, 0, 0)
  vh.after(15000, function() release(p) end)
end
local function mark(e, colour)
  local id = e and vh.marker_add_for(e, colour == "red" and "objective" or "friendly")
  if not id then return end
  ev.marks[#ev.marks + 1] = id
  if vh.has("marker_colour") then vh.marker_colour(id, colour) end
  return id
end
local function markSpot(at, colour)
  local id = vh.marker_add(at, "objective")
  if not id then return end
  ev.marks[#ev.marks + 1] = id
  if vh.has("marker_colour") then vh.marker_colour(id, colour) end
  return id
end
-- An event ends: its people go their way, its markers go. deed: what the street thinks of it (points of reputation).
local back                                       -- whoever comes back later (back.lua)
local function finish(text, reward, deed)
  if not ev then return end
  for _, m in ipairs(ev.marks) do vh.marker_remove(m) end
  if deed and deed > 0 then voice(ev.people[1], "thanks") end
  if back then back.after(ev, deed) end
  for _, p in ipairs(ev.people) do if ev.posed then S.still(p) end release(p) end
  local kind, dirty, wage, over = ev.kind, ev.dirty, ev.wage, ev.over
  if ev.panel then vh.note_close(ev.panel) end
  ev = nil
  if over then over() end
  vh.emit("guide_off", {from = ID})
  schedule()
  if deed and deed ~= 0 then S.deed(kind, {points = deed, seen = "witness"}) end
  if deed and deed > 0 or reward then            -- a parcel pays without being a good deed
    stats.done, stats.kinds[kind] = stats.done + 1, (stats.kinds[kind] or 0) + 1
    vh.emit("world_event_done", {kind = kind})
  elseif text then stats.missed = stats.missed + 1 end
  if reward and reward > 0 then
    reward = math.max(1, math.min(5000, S.wage(math.floor(reward * cfg.pay / 100 * bonus()))))
    local ok, why = vh.cash_add(reward)
    if ok then stats.earned = stats.earned + reward; income(kind, reward, dirty and "dirty" or wage and "wage" or "prize") end
    if ok then vh.note{title = "Street life", text = text, amount = "+ $" .. reward}; text = nil
    else text = text .. " (not paid: " .. tostring(why) .. ")" end
  end
  if text then vh.notify(text) end
  vh.store.set("events", stats)
end
local function candidates(from, to)              -- people on foot who are not busy with you, nearest first
  local out, p = {}, me()
  local here = pos(p)
  for _, q in ipairs(vh.nearby_people(to or 60, 24)) do
    if n("PED::IS_PED_HUMAN", q) and onFoot(q) and not isCop(q) and not (vh.story_person and vh.story_person(q)) and not n("PED::IS_PED_IN_COMBAT", q, p) and dist(pos(q), here) >= (from or 0) then out[#out + 1] = q end
  end
  return out
end
local function aimedAt(p) return n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), p) end
local function near(at, here, metres, ms, now)   -- you have stood there long enough
  if dist(at, here) > metres then ev.nearSince = nil; return false end
  ev.nearSince = ev.nearSince or now
  return now - ev.nearSince >= ms
end
-- An officer nearby takes a caught thief: he is arrested, not let go, and it pays more. Then the patrol car of City services fetches
-- him, or the officer leads him off (arrest.lua).
local arrest = load(vh.read_file("arrest.lua"), "=arrest-street")()(vh, {n = n, log = function(text) vh.log("street-life: " .. text) end, from = ID})
local function officerNear(who)
  local p = pos(who)
  for _, c in ipairs(vh.nearby_people(70, 24)) do
    if isCop(c) and alive(c) and onFoot(c) and not arrest.has(c) and dist(pos(c), p) < 70 then return c end
  end
end
local function arrested(who)
  local c = officerNear(who)
  n("TASK::TASK_HANDS_UP", who, 15000, c, -1, 0)
  n("TASK::TASK_ARREST_PED", c, who)
  if not arrest.take(who, {cops = {c}, back = release}) then vh.after(25000, function() release(who); release(c) end) end
end
local function handOver(thief)
  if officerNear(thief) then
    for i, q in ipairs(ev.people) do if q == thief then table.remove(ev.people, i); break end end
    arrested(thief)
    return true
  end
  flee(thief, me(), 150)
  return false
end
-- Nothing happens by chance in the two prisons (a street fight began in the yard of Hamlet, 2026-12-22): middle and metres.
local PRISONS = {{-2830, -2880, 230}, {-5070, 1710, 230}}
local function inPrison(p)
  local at = pos(p)
  for _, z in ipairs(PRISONS) do if (at.x - z[1]) ^ 2 + (at.y - z[2]) ^ 2 < z[3] ^ 2 then return true end end
  return false
end
local function startEvent(forced, only)
  local p = me()
  if ev or not p or n("ENTITY::IS_ENTITY_DEAD", p) then return false end
  if not forced and (wanted(p) or vh.ticks() - otherAt < 8000 or inPrison(p) or vh.has("mission") and vh.mission() == true) then return false end
  local order = only and {only} or {}
  for _, k in ipairs(only and {} or ALL) do if cfg["ev_" .. k[1]] then order[#order + 1] = k[1] end end
  if not only and cfg.ranks and cfg.gangs then for _, k in ipairs(JOBS) do order[#order + 1] = k[1] end end
  for i = #order, 2, -1 do local j = math.random(i); order[i], order[j] = order[j], order[i] end
  if first then first(order) end
  for _, k in ipairs(order) do
    ev = {kind = k, people = {}, marks = {}, limit = cfg.limit, started = vh.ticks()}
    if KINDS[k](p) then
      vh.log("event: " .. k)
      return true
    end
    ev = nil
  end
  return false
end
local nextTell = 0
local function eventFrame(now)
  if not ev then
    if nextAt == 0 then schedule() end
    if now >= nextAt and not menuOpen and cfg.events then
      if not startEvent(false) then nextAt = now + 20000 end   -- nobody suitable around: again in 20 s
    end
    return
  end
  if now >= nextTell then nextTell = now + 3000; vh.emit("event_running", {id = ID}) end
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then return finish("The event is over") end
  local left = ev.limit * 1000 - (now - ev.started)
  if left < 0 then return finish(ev.late or "Too late, the event is over", nil, ev.lateDeed) end
  vh.task_line("event", {left = ev.line, right = math.ceil(left / 1000) .. " s", warn = left < 15000})
  return STEP[ev.kind](p, pos(p), now)
end
vh.on("menu_opened", function() menuOpen = true end)
vh.on("menu_closed", function() menuOpen = false end)
vh.on("wanted_changed", function(_, v)
  if ev and type(v) == "table" and v.level > 0 and not ev.fights then finish("The police came, the event is over") end
end)

-- One question of the event, in the panels: "yes" is what ev.yes waits for, "no" ends it for this time.
local function question(how, spec)
  if ev.panel or ev.told then return end
  local this = ev
  spec.on_answer = function(id)
    this.panel = nil
    if ev ~= this then return end
    if id == "yes" then ev.yes = true elseif id == "no" and spec.on_no then spec.on_no() end
  end
  ev.told, ev.panel = true, vh[how](spec)
end
local function answer()                          -- the key: yes
  if ev and ev.can then ev.yes = true end
end
local function ask(spec)                         -- a question with more than two answers: which one lies in ev.pick then
  if ev.panel or ev.told then return end
  local this, copy = ev, {}
  for k, v in pairs(spec) do copy[k] = v end
  copy.on_answer = function(id)
    this.panel = nil
    if ev == this then ev.pick = id end
  end
  ev.told, ev.panel = true, vh.talk(copy)
end
-- What the other files of this mod need from this one.
local H = {vh = vh, S = S, n = n, KINDS = KINDS, STEP = STEP, pos = pos, dist = dist, alive = alive, onFoot = onFoot, finish = finish, mark = mark, markSpot = markSpot,
           hold = hold, release = release, flee = flee, money = money, candidates = candidates, stood = near, question = question, ask = ask, handOver = handOver,
           officerNear = officerNear, arrested = arrested, income = income, ev = function() return ev end, cfg = function() return cfg end}
function H.some(e) return e ~= nil and e ~= 0 and e or nil end
function H.offence(what, grade, evidence)        -- you did something the police write down when Police supremacy is on
  vh.emit("offence", {id = ID .. "-" .. vh.ticks(), from = ID, what = what, grade = grade, seen = "witness", evidence = evidence, area = S.area(), day = S.day()})
end
load(vh.read_file("more.lua"), "=street-more")()(H)

-- ---------------------------------------------------------------------------------------------------- the events
KINDS.snatch = function(p)
  local list = candidates()
  if #list < 2 then return false end
  local victim, thief = list[1], list[#list]
  if dist(pos(thief), pos(p)) < 15 then return false end
  ev.people, ev.line = {thief, victim}, "A purse snatcher runs: catch them on foot"
  hold(thief)
  n("TASK::TASK_FLEE_PED", thief, victim, 0, 0)
  mark(thief, "red")
  return true
end
STEP.snatch = function(p, here)
  local thief = ev.people[1]
  if not alive(thief) then return finish("The thief is dead. Nobody wanted that", nil, -6) end
  local d = dist(pos(thief), here)
  if d > 200 then return finish("The thief got away") end
  if d < 2.5 and onFoot(p) or (d < 25 and n("PED::IS_PED_RAGDOLL", thief)) then
    n("TASK::CLEAR_PED_TASKS", thief, true, false)
    ev.back = {key = S.keep(thief)}
    local given = handOver(thief)
    finish(given and "You caught the purse snatcher, the police take over" or "You caught the purse snatcher", money(150, 400) + (given and 100 or 0), given and 6 or 5)
  end
end
KINDS.fight = function()
  local list = candidates(6)
  if #list < 2 then return false end
  local a, b = list[1], list[2]
  if dist(pos(a), pos(b)) > 25 then return false end
  ev.people, ev.line = {a, b}, "A street fight: aim at one of them, or stand between them"
  hold(a); hold(b)
  n("TASK::TASK_COMBAT_PED", a, b, 0, 2, 0, 0)  -- 2: they fight whatever they carry, unarmed people would run
  n("TASK::TASK_COMBAT_PED", b, a, 0, 2, 0, 0)
  mark(a, "red")
  return true
end
STEP.fight = function(p, here, now)
  local a, b = ev.people[1], ev.people[2]
  if not alive(a) or not alive(b) then return finish("Too late: one of them did not get up again") end
  local q, r = pos(a), pos(b)
  local gun = dist(q, here) < 30 and (aimedAt(a) or aimedAt(b))
  if gun or onFoot(p) and near({x = (q.x + r.x) / 2, y = (q.y + r.y) / 2, z = (q.z + r.z) / 2}, here, 4, 3000, now) then
    n("TASK::CLEAR_PED_TASKS", a, true, false); n("TASK::CLEAR_PED_TASKS", b, true, false)
    if gun then
      flee(a, p, 100); flee(b, p, 100)
      return finish("You broke up the fight", money(80, 200), 2)
    end
    finish("You talked them out of it", money(120, 250), 5)     -- without a gun: worth more
  end
end
KINDS.mugger = function(p)
  local m = candidates(8)[1]
  if not m or not onFoot(p) then return false end
  ev.people, ev.fights, ev.can, ev.line = {m}, true, true, "A mugger comes for your cash: aim at them, or pay"
  hold(m)
  n("TASK::TASK_GO_TO_ENTITY", m, p, -1, 1.5, 2.0)
  mark(m, "red")
  return true
end
STEP.mugger = function(p, here, now)
  local m = ev.people[1]
  if not alive(m) or n("PED::IS_PED_RAGDOLL", m) then return finish("The mugger is down", 50, 1) end
  local d = dist(pos(m), here)
  if d < 30 and aimedAt(m) then
    n("TASK::CLEAR_PED_TASKS", m, true, false)
    flee(m, p, 150)
    return finish("You scared the mugger off", 50, 2)
  end
  if d > 120 then return finish("You lost the mugger") end
  if d < 12 then question("call", {name = "A mugger", text = "Your cash, right now!", yes = "Hand over $60", no = "No way", seconds = 12}) end
  if ev.yes and d < 10 then
    local ok = vh.cash_take(60)
    if ok then stolen(60) end
    flee(m, p, 150)
    return finish(ok and "You hand over $60, nobody gets hurt" or "Your pockets are empty: the mugger leaves")
  end
  if d < 9 and not ev.helped then                -- a good name: somebody steps in
    ev.helped = true
    if cfg.reputation and name.value >= 65 and math.random(100) <= 40 then
      local friend = candidates(0, 30)[2]
      if friend and friend ~= m then
        ev.people[2] = friend
        hold(friend)
        n("TASK::TASK_COMBAT_PED", friend, m, 0, 2, 0, 0)
        ev.friend = now
        vh.notify("Somebody knows you and steps in")
      end
    end
  end
  if ev.friend and now - ev.friend > 6000 then
    flee(m, p, 150)
    return finish("The mugger runs from the two of you", nil, 1)
  end
  if not ev.friend and near(pos(m), here, 2.5, 4000, now) then
    local sum = math.min(math.random(8, 20) * 10, vh.cash() or 0)
    local ok = sum > 0 and vh.cash_take(sum)
    if ok then stolen(sum) end
    flee(m, p, 150)
    finish(ok and "You were mugged: $" .. sum .. " gone" or "The mugger found nothing and ran")
  end
end
KINDS.wallet = function()
  local list = candidates()
  if #list < 3 then return false end
  local owner, spot = list[1], pos(list[#list])  -- the wallet lies where a person further away stands now
  if dist(spot, pos(owner)) < 20 then return false end
  ev.people, ev.spot, ev.cash, ev.line = {owner}, spot, money(8, 20) * 10, "Someone lost a wallet: find it (marker) and bring it back"
  hold(owner)
  n("TASK::TASK_STAND_STILL", owner, 90000)
  mark(owner, "green")
  ev.spotMark = markSpot(spot, "yellow")
  return true
end
STEP.wallet = function(_, here)
  local o = ev.people[1]
  if not alive(o) then return finish("The owner is gone") end
  if not ev.found and dist(ev.spot, here) < 4 then
    ev.found, ev.can, ev.yes = true, true, nil
    if ev.spotMark then vh.marker_remove(ev.spotMark) end
    ev.line = "The wallet: bring it back to its owner"
    question("call", {name = "The wallet", text = string.format("$%d inside. Nobody is looking.", ev.cash), yes = "Keep the money", no = "Bring it back", seconds = 25})
  end
  if not ev.found then return end
  if ev.yes then
    local ok = vh.cash_add(ev.cash)
    if ok then income("a wallet", ev.cash, "dirty") end
    return finish(ok and string.format("You keep the $%d. Somebody saw it", ev.cash) or "Your wallet is full", nil, ok and -8 or nil)
  end
  if dist(pos(o), here) < 3 then finish("The owner thanks you", money(80, 200), 5) end
end
-- On the ground (2026-12-22): asked of a person far away, whose body the game had put to sleep, the task ended the game.
-- So only near you, on foot, not lying there already, and never while the game is paused.
local function layDown(who, here)
  if (vh.has("paused") and vh.paused()) or not alive(who) or dist(pos(who), here) > 45 then return false end
  if not n("PED::IS_PED_ON_FOOT", who) or n("PED::IS_PED_RAGDOLL", who) then return false end
  n("TASK::TASK_KNOCKED_OUT", who, KNOCKED, false)
  return true
end
KINDS.faint = function()
  local p = candidates(12)[1]
  if not p then return false end
  ev.people, ev.line, ev.late, ev.lateDeed, ev.nextDown = {p}, "Somebody fainted: stand by them for 6 s", "Nobody helped. They got up on their own", 0, 0
  hold(p)
  mark(p, "green")
  return true
end
STEP.faint = function(p, here, now)
  local who = ev.people[1]
  if not alive(who) then return finish("Nobody can help them any more", nil, -5) end
  if dist(pos(who), here) > 90 then return finish("Somebody else looked after them", nil, 0) end
  if now >= ev.nextDown then ev.nextDown = now + 6000; layDown(who, here) end
  if onFoot(p) and near(pos(who), here, 3, 6000, now) then finish("They are back on their feet, thanks to you", money(60, 180), 6) end
end
KINDS.tourist = function(p)
  local t = candidates(8)[1]
  if not t or not onFoot(p) or not vh.has("road_near") then return false end
  local here, angle, far = pos(p), math.random() * 2 * math.pi, 130 + math.random() * 90
  local goal = vh.road_near({x = here.x + math.cos(angle) * far, y = here.y + math.sin(angle) * far, z = here.z})
  if not goal or dist(goal, here) < 80 or dist(goal, here) > 320 then return false end
  ev.people, ev.goal, ev.line, ev.nextStep = {t}, goal, "A lost tourist: walk them to the marker", 0
  ev.limit = math.max(cfg.limit, 240)
  hold(t)
  mark(t, "green")
  markSpot(goal, "yellow")
  vh.emit("guide_to", {name = "The tourist's goal", x = goal.x, y = goal.y, z = goal.z, from = ID})   -- Map markers shows the way
  return true
end
STEP.tourist = function(p, here, now)
  local t = ev.people[1]
  if not alive(t) then return finish("The tourist is gone", nil, -6) end
  local at = pos(t)
  if dist(at, here) > 60 then return finish("You lost the tourist", nil, -1) end
  if now >= ev.nextStep then ev.nextStep = now + 3000; n("TASK::TASK_GO_TO_ENTITY", t, p, -1, 2.0, 2.0) end
  if dist(here, ev.goal) < 15 and dist(at, ev.goal) < 22 then
    finish("The tourist thanks you and takes a picture", money(120, 300), 6)
  end
end
KINDS.hungry = function(p)
  local h = candidates(6)[1]
  if not h or not onFoot(p) then return false end
  ev.people, ev.can, ev.line = {h}, true, "Somebody is hungry: go to them and talk"
  ev.late, ev.nextStep = "The hungry stranger moves on", 0
  hold(h)
  mark(h, "green")
  return true
end
STEP.hungry = function(p, here, now)
  local h = ev.people[1]
  if not alive(h) then return finish("The stranger is gone", nil, -5) end
  if dist(pos(h), here) > 80 then return finish() end
  if now >= ev.nextStep then ev.nextStep = now + 6000; n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", h, p, -1, 0.0, 0.0, 0.0) end
  if dist(pos(h), here) < 3.5 and onFoot(p) then
    question("talk", {ped = h, name = "Hungry stranger", text = "\"Could you spare something to eat?\"", seconds = 25,
      options = {{id = "yes", text = "Buy a meal", right = "$15"}, {id = "no", text = "Not today"}}, on_no = function() finish() end})
  elseif dist(pos(h), here) > 8 and not ev.panel then ev.told = nil end   -- come back and they ask again
  if not ev.yes then return end
  if dist(pos(h), here) > 4 then ev.yes, ev.told = nil, nil; return vh.notify("Stand next to them") end   -- there they ask again
  local ok, why = vh.cash_take(15)
  if not ok then return finish("No meal: " .. tostring(why)) end
  vh.emit("expense", {from = ID, what = "a meal for somebody", sum = 15})
  finish("A warm meal. They won't forget it", nil, 7)
end

-- ---------------------------------------------------------------------------------------------------- gangs
local GANGS = {san4san = "San4San", polillanegra = "Polilla Negra", m7mara = "M7 Mara", koltandassoc = "Kolt & Associates", guardia = "Guardia",
               italian = "The Italians", kingfishers = "Kingfishers", finalchapter = "Final Chapter", coa = "The Cartel"}
local gangs = vh.store.get("gangs", {})          -- id -> {v = 0 to 100, x, y, z, day}
local gangModel, near, hurtOnes, hurtCount = {}, nil, {}, 0
local watched = {}                               -- gang people of the last look: the dead are no longer among the people nearby
local nextGang, nextAnger, nextHelp, nextStare, nextWord = 0, 0, 0, 0, 0
local angry = {}                                 -- who was sent after you: {ped, till}
local function gangOf(p)
  local key = vh.model_key(p)
  if key == nil then return nil end
  if gangModel[key] == nil then
    local id = string.lower(vh.model_name(key) or ""):match("^g_[mf]_[a-z]_(%w+)")
    gangModel[key] = id and GANGS[id] and id or false
  end
  return gangModel[key] or nil
end
local function mood(v) return v >= 75 and "friends" or v >= 55 and "friendly" or v > 35 and "neutral" or v > 20 and "they dislike you" or "hostile" end
local function today() return n("CLOCK::GET_CLOCK_DAY_OF_MONTH") end
local function opinion(id, by, why)
  local g = gangs[id]
  if not g then g = {v = 50}; gangs[id] = g end
  local was = mood(g.v)
  g.v = math.max(0, math.min(100, g.v + by))
  vh.store.set("gangs", gangs)
  if by ~= 0 then vh.log(string.format("gang %s: %+d (%s), now %d", id, by, why, g.v)) end
  if mood(g.v) ~= was then vh.notify(GANGS[id] .. ": " .. mood(g.v)) end
end
local function calmDown()
  for _, a in ipairs(angry) do release(a.ped) end
  angry = {}
end
local function gangTick(now)
  if now < nextGang then return end
  nextGang = now + 2000
  for i = #angry, 1, -1 do if now > angry[i].till or not alive(angry[i].ped) then release(angry[i].ped); table.remove(angry, i) end end
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then near = nil; return end
  if not cfg.gangs then near = nil; return end
  local here, found, foes = pos(p), {}, {}
  if hurtCount > 60 then hurtOnes, hurtCount = {}, 0 end
  for _, w in ipairs(watched) do
    if there(w.ped) and n("ENTITY::IS_ENTITY_DEAD", w.ped) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", w.ped, p, true, false) then
      opinion(w.id, hurtOnes[tostring(w.ped)] and -8 or -20, "one of them was killed")   -- twenty in all
    end
  end
  watched = found
  local around = vh.nearby_people(45, 32)
  for _, q in ipairs(around) do
    local id = there(q) and gangOf(q)
    if id then
      found[#found + 1] = {ped = q, id = id}
      if not hurtOnes[tostring(q)] and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q, p, true, false) then
        hurtOnes[tostring(q)] = true
        hurtCount = hurtCount + 1
        opinion(id, -12, "one of them was hurt")
      end
    elseif there(q) and not isCop(q) and n("PED::IS_PED_IN_COMBAT", q, p) then foes[#foes + 1] = q end
  end
  local was = near and near.id
  near = found[1]
  if not near then return end
  local id = near.id
  local g = gangs[id]
  if not g then opinion(id, 0); g = gangs[id]; vh.notify("You met people of " .. GANGS[id] .. ". They will remember you") end
  if g.day ~= today() then                       -- once a day of the clock an opinion moves a little towards the middle
    if g.day and g.v ~= 50 then g.v = g.v + (g.v < 50 and 1 or -1) end
    g.day = today()
    local at = pos(near.ped)
    g.x, g.y, g.z = at.x, at.y, at.z
    vh.store.set("gangs", gangs)
  end
  if was ~= id and now >= nextWord then             -- what they think of you, out loud
    nextWord = now + 30000
    voice(near.ped, g.v <= 35 and "insult" or g.v >= 60 and "greet_friendly" or "greet")
  end
  if was ~= id and g.v <= 35 and now >= nextAnger - 30000 then vh.notify(GANGS[id] .. " don't want you here") end
  if vh.has("mission") and vh.mission() == true then return end
  local function able(q) return alive(q) and onFoot(q) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", q) end
  if g.v <= 20 and now >= nextAnger and not wanted(p) then
    nextAnger = now + 60000
    if math.random(100) <= cfg.anger then
      local sent = 0
      for _, f in ipairs(found) do
        if sent < 3 and f.id == id and able(f.ped) and dist(pos(f.ped), here) < 30 then
          sent = sent + 1
          angry[#angry + 1] = {ped = f.ped, till = now + 45000}
          n("TASK::TASK_COMBAT_PED", f.ped, p, 0, 2, 0, 0)
        end
      end
      if sent > 0 then vh.notify(GANGS[id] .. " come for you: leave their street"); vh.log("gang " .. id .. ": " .. sent .. " attack") end
    end
  elseif g.v >= 75 and #foes > 0 and now >= nextHelp then
    nextHelp = now + 30000
    local sent = 0
    for _, f in ipairs(found) do
      if sent < 2 and f.id == id and able(f.ped) then
        sent = sent + 1
        angry[#angry + 1] = {ped = f.ped, till = now + 30000}
        n("TASK::TASK_COMBAT_PED", f.ped, foes[1], 0, 2, 0, 0)
      end
    end
    if sent > 0 then vh.notify(GANGS[id] .. " step in for you"); vh.log("gang " .. id .. ": " .. sent .. " help") end
  end
end
local function gift()
  if not near or not alive(near.ped) then return vh.notify("No gang people near you") end
  local id = near.id
  if gangs[id].gift == today() then return vh.notify(GANGS[id] .. ": that was enough for today") end
  local sum = 200                                 -- it stands in the row: the same in every balance
  local ok, why = vh.cash_take(sum)
  if not ok then return vh.notify("Not given: " .. tostring(why)) end
  vh.emit("expense", {from = ID, what = "a present for " .. GANGS[id], sum = sum, kind = "dark"})
  gangs[id].gift = today()
  opinion(id, 10, "a present")
  voice(near.ped, "thanks")
  vh.notify("$" .. sum .. " for " .. GANGS[id] .. ". They like that")
end
local function favour()
  if not near or not alive(near.ped) then return vh.notify("No gang people near you") end
  local id = near.id
  local g = gangs[id]
  if g.v < 75 then return vh.notify(GANGS[id] .. ": only for friends (75 of 100)") end
  if g.favour == today() then return vh.notify(GANGS[id] .. ": ask again tomorrow") end
  local sum = S.wage(300)
  local ok, why = vh.cash_add(sum)
  if not ok then return vh.notify("Not paid: " .. tostring(why)) end
  income("a favour", sum, "dirty")
  g.favour = today()
  opinion(id, -5, "a favour")
  vh.notify(GANGS[id] .. " lend you a hand: $" .. sum)
end
KINDS.parcel = function(p)
  if not cfg.gangs or not near or not alive(near.ped) or gangs[near.id].v <= 35 or not vh.has("road_near") then return false end
  local here, angle, far = pos(p), math.random() * 2 * math.pi, 300 + math.random() * 400
  local goal = vh.road_near({x = here.x + math.cos(angle) * far, y = here.y + math.sin(angle) * far, z = here.z})
  if not goal or dist(goal, here) < 200 then return false end
  ev.goal, ev.gang, ev.line = goal, near.id, "A parcel for " .. GANGS[near.id] .. ": take it to the marker"
  ev.limit, ev.late, ev.lateDeed = math.max(150, math.floor(dist(goal, here) / 3)), "Too late with the parcel", 0
  ev.fights, ev.dirty = true, true               -- the police don't end it
  markSpot(goal, "yellow")
  vh.emit("guide_to", {name = "The parcel's goal", x = goal.x, y = goal.y, z = goal.z, from = ID})
  return true
end
STEP.parcel = function(_, here)
  if dist(here, ev.goal) > 15 then return end
  local id = ev.gang
  finish("Parcel delivered for " .. GANGS[id], money(150, 350))
  opinion(id, 8, "a parcel")
end
-- Somebody you helped once asks for a favour, or has work (back.lua): something small, two streets on.
KINDS.errand = function(p)
  if not vh.has("road_near") then return false end
  local here, angle, far = pos(p), math.random() * 2 * math.pi, 200 + math.random() * 300
  local goal = vh.road_near({x = here.x + math.cos(angle) * far, y = here.y + math.sin(angle) * far, z = here.z})
  if not goal or dist(goal, here) < 120 then return false end
  ev.goal, ev.line, ev.limit, ev.late, ev.lateDeed = goal, "A parcel for somebody you know: take it to the marker", 420, "Too late with the parcel", -1
  markSpot(goal, "yellow")
  vh.emit("guide_to", {name = "The parcel's goal", x = goal.x, y = goal.y, z = goal.z, from = ID})
  return true
end
STEP.errand = function(_, here)
  if dist(here, ev.goal) > 15 then return end
  if ev.wage then finish("Delivered. The money is as good as promised", money(200, 400), 2)
  else finish("Delivered. Somebody hugs you", nil, 6) end
end
function H.errand(work)
  if not startEvent(true, "errand") then return false end
  ev.wage = work
  return true
end
H.GANGS, H.gangOf, H.opinion, H.near, H.gangs = GANGS, gangOf, opinion, function() return near end, function() return gangs end
local ranks = load(vh.read_file("ranks.lua"), "=street-ranks")()(H)
back = load(vh.read_file("back.lua"), "=street-back")()(H)
local function stare(now)                        -- blood on you: somebody close by gets away from you
  if not cfg.looks or now < nextStare or now - looks.at > 6000 or looks.blood < 40 then return end
  nextStare = now + 45000
  if ev or vh.has("mission") and vh.mission() == true then return end
  local p = me()
  for _, q in ipairs(p and vh.nearby_people(7, 8) or {}) do
    if alive(q) and onFoot(q) and not isCop(q) and not gangOf(q) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", q) and n("PED::IS_PED_HUMAN", q) then
      n("TASK::TASK_FLEE_PED", q, p, 0, 0)
      vh.after(12000, function() release(q) end)
      return vh.notify("They see the blood on you and get away")
    end
  end
end
vh.on("places_ask", function()                   -- Map markers: where each gang was seen last
  local list = {}
  for id, g in pairs(gangs) do if GANGS[id] and g.x then list[#list + 1] = {name = GANGS[id] .. ", " .. mood(g.v), x = g.x, y = g.y, z = g.z} end end
  table.sort(list, function(a, b) return a.name < b.name end)
  if #list > 0 then vh.emit("places", {from = "Gangs", list = list}) end
end)

vh.on_frame(function() local now = vh.ticks(); eventFrame(now); gangTick(now); stare(now) end)
vh.on("player_spawned", function() areas.jump(); arrest.stop("the game was loaded") end)
vh.on_stop(function() finish(); calmDown(); ranks.stop(); back.stop(); arrest.stop() end)              -- markers and people of a running event
local page

page = vh.page("Street life")
page:section("Status")
page:status("Now", function() return ev and ev.line or "Nothing going on" end)
page:status("Last arrest", arrest.text)
page:status("Helped / missed", function() return stats.done .. " / " .. stats.missed end)
page:status("Earned", function() return "$" .. stats.earned end)
page:status("Most often", function()
  local best, name = 0, "-"
  for _, l in ipairs({ALL, JOBS}) do for _, k in ipairs(l) do if (stats.kinds[k[1]] or 0) > best then best, name = stats.kinds[k[1]], k[2] end end end
  return name
end)
local function startNow(only)
  if ev then return vh.notify("One is running: " .. ev.line) end
  if not startEvent(true, only) then vh.notify("Nobody suitable around. Try it in a busier street") end
end
page:section("Events")
page:action("Start an event now", function() startNow() end)
page:help("People who are already in the street take part. Only the runaway dog is made for you.")
page:action("End the event", function() if ev then finish("Event ended") end end)
page:section("Start one of them")
for _, k in ipairs(ALL) do page:action(k[2], function() startNow(k[1]) end); page:help(k[3]) end
page:section("Reputation")
page:status("The street calls you", function() return cfg.reputation and string.format("%s (%d of 100)", title(), name.value) or "off" end)
page:status("You are in", function() return cfg.reputation and areas.here() .. (areas.known() and ", they know you" or ", nobody knows you yet") or "off" end)
page:status("Elsewhere", function() return cfg.reputation and areas.others() or "off" end)
page:help("Each part of town has its own opinion. Only what somebody sees counts, and a day later the parts next door have heard of it.")
page:status("Good deeds in a row / best", function() return name.streak .. " / " .. name.best end)
page:status("Rewards now", function() return string.format("%d %%", math.floor(bonus() * cfg.pay + 0.5)) end)
page:action("Start over as a stranger", function() name = {value = 50, streak = 0, best = name.best}; areas.reset(); nameBefore = 50; saveName(); vh.notify("Nobody knows you") end)
page:section("People who come back")
page:status("They still think of you", function() return cfg.back and tostring(back.count()) or "off" end)
page:action("See the next one now", back.now)
page:help("Whom you helped or caught looks for you after a day or two: with a present, a request, work, or an old grudge.")
page:section("Gangs")
page:status("Near you", function()
  if not cfg.gangs then return "off" end
  return near and gangs[near.id] and string.format("%s, %s (%d)", GANGS[near.id], mood(gangs[near.id].v), gangs[near.id].v) or "nobody"
end)
page:status("What they think of you", function()
  local list = {}
  for id, g in pairs(gangs) do if GANGS[id] then list[#list + 1] = GANGS[id] .. " " .. g.v end end
  table.sort(list)
  return #list > 0 and table.concat(list, ", ") or "you met none yet"
end)
page:action("Give the gang near you $200", gift)
page:help("Once a day, ten points of friendship. Hurting one of them costs twelve, killing one twenty.")
page:action("Ask them for a favour", favour)
page:help("Friends (75 and more) lend you $300, less while Economy balances the money, once a day. At 20 or less they attack you on sight, unless a mission runs.")
page:action("Make peace with all gangs", function() gangs = {}; near = nil; calmDown(); vh.store.set("gangs", gangs); vh.notify("The gangs forget you") end)
page:section("Work for the gangs (in testing)")
page:status("Your ranks", ranks.text)
for _, k in ipairs(JOBS) do
  page:action(k[2], function() if cfg.ranks then startNow(k[1]) else vh.notify("Switch on: Ranks in the gangs") end end)
  page:help(k[3])
end
page:action("Start a clash", ranks.clash)
page:help("Two gangs in one street go for each other, and an officer who is there takes one of them.")
cfg = page:settings({
  {id = "events", label = "Events happen by themselves", section = "Settings", default = true},
  {id = "reputation", label = "Reputation", default = true, help = "Better pay and help with a good name, more muggers with a bad one. Wanted stars lower it."},
  {id = "every", label = "One about every", min = 0.5, max = 15, step = 0.5, default = 3, unit = "min"},
  {id = "limit", label = "Time you have", min = 30, max = 240, step = 10, default = 90, unit = "s"},
  {id = "pay", label = "Reward", min = 25, max = 300, step = 25, default = 100, unit = "%", help = "100 % is $50 to $500, through the game's own pay-in."},
  {id = "looks", label = "My looks matter", default = true, help = "With Needs: dirty or bloody you earn a quarter less, and people get away from blood."},
  {id = "gangs", label = "Gangs remember me", section = "Gangs' memory", default = true},
  {id = "anger", label = "Hostile gangs attack", min = 0, max = 100, step = 10, default = 50, unit = "%", help = "The chance each minute you are near them. 0: they only grumble."},
  {id = "ev_snatch", label = "Purse snatchers", section = "Which ones", default = true},
  {id = "ev_fight", label = "Street fights", default = true},
  {id = "ev_mugger", label = "Muggers", default = true},
  {id = "ev_wallet", label = "Lost wallets", default = true},
  {id = "ev_faint", label = "Somebody fainted", default = true},
  {id = "ev_tourist", label = "Lost tourists", default = true},
  {id = "ev_hungry", label = "Hungry strangers", default = true},
  {id = "ev_parcel", label = "Parcels for a gang", default = true},
  {id = "ev_music", label = "Street musicians", default = true},
  {id = "ev_dog", label = "Runaway dogs", default = true},
  {id = "ev_drunk", label = "Drunks without a way home", default = true},
  {id = "ev_lost", label = "Confused old people", default = true},
  {id = "ev_quarrel", label = "Neighbours' quarrels", default = true},
  {id = "ev_charity", label = "Fake charity collectors", default = true},
  {id = "ev_proposal", label = "Proposals", default = true},
  {id = "ev_key", label = "Open cars with the key in", default = true},
  {id = "back", label = "People come back", section = "Later", default = true, help = "At most one visitor of all mods in ten minutes, never during a mission."},
  {id = "ranks", label = "Ranks in the gangs", section = "In testing", default = false, help = "Jobs for a gang and six ranks. What helps one gang harms its neighbour."},
  {id = "clash", label = "Gangs clash", default = false, help = "Two gangs in one street go for each other. Never seen in the game yet."},
}, function(id) if id == "every" then schedule() end end)
page:section("Keys")
page:key("yes", "Say yes in an event", nil, answer)
page:help("The panel shows its own keys (J and N, or yours under ME > View). This one is only for a second key.")
page:key("now", "Start an event now", nil, function() startNow() end)
