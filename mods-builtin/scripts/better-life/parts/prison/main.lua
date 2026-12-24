-- Prison: a short sentence after an arrest, in the prison the game's world has (Hamlet). Built-in mod of VINCO (PolyForm Noncommercial 1.0.0).
-- In testing, first stage. Nothing is built, and the police stay as they are for everybody else.
--   the arrest      told by the game's own answers (IS_PLAYER_BEING_ARRESTED and three more). Which of them speaks in a real arrest
--                   is not measured yet; without any, a dark screen soon after stars that leaves you elsewhere with less money counts
--   the question    a panel, once the game has let you go and saved. Only a yes starts a sentence. Gave yourself up to Police Supremacy as
--                   a scene (City services)? Then you stand in the hall already when it comes. Its cuffs are not taken for a real arrest
--   the station     the hall of the police station, in front of its desk. Twice on 2026-12-22 an officer went for you there after about
--                   20 s, without stars and without your doing, and once the game gave four stars after 25 s
--   the yard        its guards call four stars after about ten seconds without protection (measured)
--   the protection  the menu's own rows "Never wanted" and "Police ignore you" are on in both, and as they were afterwards. With them the
--                   yard gave no stars in 60 and 44 s (measured). Whoever turns on you all the same is told to stop and left without
--                   ideas of their own until you are gone. Does one not let go, or do stars come: out of the yard into the station, and
--                   the yard is closed for this sentence; out of the station home. Hit or shoot one in the station, and it is over
--   things to do    walk to a symbol, use it, stay there for twelve seconds: twenty seconds less. No animations yet
--   bail            asked first; out of the wallet (vh.cash_take) or the account (vh.bank_take). The only thing here that costs money
--   the infirmary   who dies in there wakes up in it, and the sentence goes on. The game's own way back to life and its hospital
--                   charge are waited for and never touched. It is a FURNISHED room: neither the map nor the interiors' names know an
--                   infirmary near either prison, so a bed, a screen, a trolley, a monitor and one medic stand in the warehouse of
--                   Hamlet (nobody there) while you are in it. With spawning off it is the bare room
--   the end         served or paid: where the game itself lets people of Hamlet go. Everything else: back to where you were
--   the day         day.lua: ten real minutes from roll call to lock-up on a clock of the prison's own, work with a wage, a guard with a
--                   round, four inmates, telephone and visits. Switched off it is the short course of before: station, yard, things to do
--   afterwards      after.lua: probation, whom you met in there, the sentence of a court (event "verdict"), the search after a way out
-- Ways out that give everything back: another character, a mission, a load, a real arrest, being moved far away, "Stop it",
-- switching this part off, an error. The place you came from is kept in vh.store, for a game that ends or loads in between.
-- Clothes are not touched, weapons stay in your bag (only the hand is empty).
-- Events: "custody" {on, place} every three seconds, and "event_running" {id} so that the street and the traffic keep still.
-- "hospital_bill" {amount = 0} when you come back to life in custody: Injuries and Hardcore leave their own bills out.

local ID = "prison"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local STATION = {x = -2654.6, y = -3530.5, z = 10.4, reach = 25, name = "Hamlet police station"}
local YARD = {x = -2789.4, y = -2888.6, z = 12.1, reach = 55, name = "Hamlet prison yard"}   -- open ground; -2775.4, -2902.2 is right at the door of a booth
-- A warehouse, read out of the pictures of 2026-12-22. Its floor is at 8.9: you stood at 9.9 there. At -2485.0, -3407.0, where you were
-- put before, something 0.8 m high loads a moment later and lifted you onto it, and the furniture was measured from up there.
local SICKBAY = {x = -2488.2, y = -3411.6, z = 9.9, h = -1.16, reach = 12, floor = 8.9, name = "Prison infirmary"}
local SICKROOM = {                                -- what stands there, on the free floor; each of these things has its origin at its feet
  {model = "prop_am_bed_medical_01b", x = -2485.0, y = -3410.0, h = 0},
  {model = "prop_am_screen_privacy_01a", x = -2483.4, y = -3410.0, h = math.pi / 2},
  {model = "prop_am_trolley_medical_01a", x = -2486.5, y = -3410.8, h = math.pi / 2},
  {model = "prop_am_monitor_medical_02a", x = -2486.3, y = -3412.0, h = 0},
  {model = "s_f_x_aa_medicalstaff_00", x = -2486.4, y = -3409.0, h = -0.61, person = true},
}
local GATE = {x = -3276.3, y = -2983.3, z = 8.3}  -- where the game set the player down after two arrests in Hamlet
local JOBS = {                                    -- places whose floor and free way were measured
  station = {
    {id = "statement", text = "Give your statement", doing = "Giving a statement", icon = "book", x = -2661.5, y = -3526.5, z = 10.4},
    {id = "floor", text = "Mop the floor", doing = "Mopping the floor", icon = "drop", x = -2664.0, y = -3530.5, z = 10.4},
    {id = "forms", text = "Fill in the forms", doing = "Filling in forms", icon = "note", x = -2648.6, y = -3530.5, z = 10.4},
  },
  yard = {
    {id = "litter", text = "Pick up litter", doing = "Picking up litter", icon = "bag", x = -2775.4, y = -2875.2, z = 12.1},
    {id = "workout", text = "Work out", doing = "Working out", icon = "dumbbell", x = -2748.4, y = -2887.2, z = 12.1},
    {id = "benches", text = "Clean the benches", doing = "Cleaning the benches", icon = "star", x = -2802.4, y = -2887.2, z = 12.1},
  },
  infirmary = {},
}
local JOB_TIME, JOB_WORTH, JOB_REACH = 12000, 20000, 3
local STATION_MOST = 60000                        -- the first third of the sentence, at most a minute
local BED_TIME, STATION_AGAIN = 20000, 20000      -- in the infirmary; then at least this long in the station before the yard
local SAVED, DOWN_MOST = 10000, 180000            -- after the game brought you back it saves (about 8 s after an arrest); the longest wait for it
local GUARD_NEAR, FAR = 15, 400                   -- metres: a guard who fights you; moved by something else
local CALM_MOST = 6                               -- looks in a row (four a second) an officer or a guard may go on fighting you
local BAIL = {250, 500, 1000, 2500}               -- dollars for each minute that is left
local TAB, ROWS = "Wanted", {"Never wanted", "Police ignore you"}
local UNARMED = {[0x5595784F] = true, [0xA2719263] = true}    -- the first is what this game's empty hand takes
local COP = vh.joaat("cop")

local cfg = {ask = true, minutes = 3, yard = true, bail = 2, day = true, length = 1, people = true, bully = 2, probation = true, crowd = false, crowd_n = 6, escape = false, grudge = false}
local D, A                                        -- day.lua and after.lua, loaded further down
local c                                           -- the sentence that runs, or nil
local question                                    -- the panel that asks after an arrest
local panel                                       -- the open question, whichever: {id, answer}

local function n(name, ...) return vh.native(name, ...) end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function dead(e) return n("ENTITY::IS_ENTITY_DEAD", e) end
local function stars() local p = me(); return p and n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0 end
local function log(text) vh.log("prison: " .. text) end
local function say(text) vh.notify("Prison: " .. text) end
local function clockText(ms) local s = math.max(0, math.ceil(ms / 1000)); return string.format("%d:%02d", s // 60, s % 60) end
local function modelOf(p) return string.format("%X", vh.model_key(p) or 0) end
local PLACES = {station = STATION, yard = YARD, infirmary = SICKBAY}
local NAMES = {station = "police station", yard = "prison yard", infirmary = "infirmary"}
local HEADS = {station = "Police station", yard = "Prison yard", infirmary = "Infirmary"}
local function place(p) return PLACES[p] end
local function dark() return n("CAM::IS_SCREEN_FADED_OUT") or n("CAM::IS_SCREEN_FADING_OUT") or n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") end
local function calendar()                         -- minutes that only ever grow in one game: less than before means an older save
  return (((n("CLOCK::GET_CLOCK_YEAR") or 0) * 12 + (n("CLOCK::GET_CLOCK_MONTH") or 0)) * 31 + (n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 0)) * 1440 +
    (n("CLOCK::GET_CLOCK_HOURS") or 0) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0)
end
-- vh.decide, answered once: by you, or by the release test (event "custody_test").
local function decide(spec)
  local answer, done = spec.on_answer, false
  spec.on_answer = function(...)
    if done then return end
    done, panel = true, nil
    answer(...)
  end
  local id, why = vh.decide(spec)
  if id and not done then panel = {id = id, answer = spec.on_answer} end
  return id, why
end
local function money() local a, b = vh.cash(), vh.bank(); return a and b and a + b or nil end

-- The nearest guard or officer who fights you, in metres; all of them; and whether you hurt one who does or who was calmed.
-- Prison guards are in the game's group COP as well (measured).
local function guardNear(ped)
  local at, best, all, hurt = posOf(ped), nil, {}, false
  for _, q in ipairs(vh.nearby_people(GUARD_NEAR, 24)) do
    if n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", q) == COP then
      local d, fights = flat(at, posOf(q)), n("PED::IS_PED_IN_COMBAT", q, ped)
      if fights and d <= GUARD_NEAR then
        all[#all + 1] = q
        if not best or d < best then best = d end
      end
      if (fights or c.calmed[tostring(q)]) and n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q, ped, true, true) then hurt = true end
    end
  end
  return best, all, hurt
end
-- Officers and guards who turn on you: their target and their task go, and they take no notice until you leave the room.
-- False: one of them does not let go of it.
local function calm(ped, all)
  local still = {}
  for _, q in ipairs(all) do
    local key = tostring(q)
    local o = c.calmed[key]
    if not o then
      o = {ped = q, looks = 0}
      c.calmed[key], c.calms = o, c.calms + 1
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q, true)
      log(string.format("officer %d turned on you after %.1f s in the %s, %.0f m away: calmed", c.calms, (vh.ticks() - (c.since or vh.ticks())) / 1000, c.place, flat(posOf(ped), posOf(q))))
    end
    o.looks, still[key] = o.looks + 1, true
    if o.looks > CALM_MOST then return false end
    n("PED::_REMOVE_TARGET", q, ped)
    n("TASK::CLEAR_PED_TASKS", q, false, false)
  end
  for key, o in pairs(c.calmed) do
    if not still[key] and o.looks > 0 then o.looks = 0; log("an officer has let go of you") end
  end
  return true
end
local function calmBack(of)                       -- they have their own mind again
  for _, o in pairs(of.calmed) do
    if n("ENTITY::DOES_ENTITY_EXIST", o.ped) then n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", o.ped, false) end
  end
  of.calmed = {}
end

-- ---------------------------------------------------------------------------------------------------- giving things back
local function rowsOn()                           -- true: both rows are on; the ones that were off are noted
  if c.rows then return true end                  -- brought back into the yard: they are on already
  if not vh.has("row") or not vh.has("row_state") then return false end
  local mine = {}
  for _, r in ipairs(ROWS) do
    local ok, on = vh.row_state(TAB, r)
    if not ok then return false end
    if not on then mine[#mine + 1] = r end
  end
  c.rows = mine
  for _, r in ipairs(mine) do
    local ok, why = vh.row(TAB, r, true)
    if not ok then log("row " .. r .. ": " .. tostring(why)); return false end
  end
  return true
end
local function rowsBack(rows)
  for _, r in ipairs(rows or {}) do
    local ok, on = vh.row_state(TAB, r)
    if ok and on then vh.row(TAB, r, false) end
  end
end
local function put(ped, at, h)
  n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = at.x, y = at.y, z = at.z})
  n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = at.x, y = at.y, z = at.z}, false, false, false, 0.0)
  if h then n("ENTITY::SET_ENTITY_HEADING", ped, h) end
end
local function remember()                         -- for a game that ends or loads while you are in there
  vh.store.set("open", {x = c.home.x, y = c.home.y, z = c.home.z, h = c.home.h, model = c.model, session = tostring(vh.session()), rows = c.rows or {}})
end
local function hidePrompts()
  for id, note in pairs(c.prompts) do vh.note_close(note); c.prompts[id] = nil end
end
local function strip(of)                          -- bed, screen and medic go
  for _, e in ipairs(of.room or {}) do vh.delete(e) end
  of.room = nil
end
local FREE = {served = "free", ["bail"] = "free", escaped = "escaped"}      -- how it ended, for what comes after; a load brings an older save, so nothing does
-- The end of a sentence, all but the place: works at once and without waiting, so vh.on_stop may use it. keep: the place you
-- came from stays noted, because somebody else is played now or a load brought you here.
local function close(why, keep)
  local was = c
  if not was then return end
  hidePrompts()
  local inside = D.over()
  if was.ask then vh.note_close(was.ask) end
  rowsBack(was.rows)
  was.rows = nil
  strip(was)
  calmBack(was)
  c = nil
  vh.task_line("custody")
  vh.dim(0, 600)
  if n("ENTITY::DOES_ENTITY_EXIST", was.ped) then
    n("ENTITY::FREEZE_ENTITY_POSITION", was.ped, false)
    if was.weapon and not dead(was.ped) then n("WEAPON::SET_CURRENT_PED_WEAPON", was.ped, was.weapon, true, 0, false, false, 0) end
  end
  if keep then
    local open = vh.store.get("open", nil)
    if type(open) == "table" then open.rows = {}; vh.store.set("open", open) end
  else vh.store.delete("open") end
  vh.emit("custody", {on = false})
  log(string.format("over: %s, %s of %s left, %d things done", why, clockText(was.left), clockText(was.total), was.count))
  if not keep then A.finish(inside, was, FREE[why] or "stopped") end
end

-- ---------------------------------------------------------------------------------------------------- on the way
-- Dark, there, the ground is loaded, light. True when you arrived and nothing came between; a newer way takes over from an older one.
local function go(at, h, caption, dress)          -- dress: what happens there before it gets light
  local mine, ped = c, c.ped
  mine.way = (mine.way or 0) + 1
  local way = mine.way
  mine.moving, mine.job = true, nil
  hidePrompts()
  D.moved()
  local function on(ms) vh.wait(ms); return c == mine and mine.way == way and me() == ped and not dead(ped) end
  vh.dim(1, 500, caption)
  if not on(600) then return false end
  calmBack(mine)
  if not dress then strip(mine) end
  n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
  put(ped, at, h)
  local loaded = false
  for i = 1, 40 do
    if not on(200) then return false end
    if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then loaded = true; break end
  end
  if not loaded then log("the ground was not reported as loaded in 8 s") end
  put(ped, at, h)
  n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
  if dress and not (on(700) and dress(mine, on)) then return false end
  vh.dim(0, 700)
  mine.moving, mine.since, mine.outAt = false, vh.ticks(), nil
  return true
end
local function heal()
  local most = n("ENTITY::GET_ENTITY_MAX_HEALTH", c.ped, false)
  if type(most) == "number" and most > 0 then n("ENTITY::SET_ENTITY_HEALTH", c.ped, most, nil, false, false) end
end
-- The room gets its bed and its medic, on its measured floor. False: somebody else took over meanwhile. Without them (spawning
-- is off, a model is not there) it is the bare room, and nothing else changes.
local function furnish(mine, on)
  if mine.room then return true end
  local room, floor, missing = {}, SICKBAY.floor, nil
  mine.room = room
  for _, f in ipairs(SICKROOM) do
    local key = vh.find_model(f.model)
    local at = {x = f.x, y = f.y, z = floor + (f.person and 1.0 or 0)}
    local e = key and (f.person and vh.spawn_ped(key, at, f.h) or not f.person and vh.spawn_object(key, at)) or nil
    if e then
      room[#room + 1] = e
      if mine.room ~= room or not on(0) then strip({room = room}); return false end
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", e, at, false, false, false, 0.0)
      n("ENTITY::SET_ENTITY_HEADING", e, f.h)
      n("ENTITY::FREEZE_ENTITY_POSITION", e, true)
      if f.person then n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", e, true) end
    else
      missing = missing or f.model
      if key then break end                       -- refused: the next one would be as well
    end
  end
  log(string.format("the infirmary: %d of %d things stand there%s, floor %.1f, your feet at %.1f", #room, #SICKROOM, missing and ", first without: " .. missing or "", floor, posOf(mine.ped).z - 1.0))
  return true
end
local function enter(where)                       -- to the station, the yard or the infirmary
  if where ~= "infirmary" and not rowsOn() then
    rowsBack(c.rows)
    c.rows = nil
    if where == "yard" then
      c.yardShut = true
      return log("the yard is left out: the menu's rows cannot be used")
    end
    log("the station without the menu's rows: they cannot be used")
  end
  remember()
  local mine = c
  c.place = where
  local p = place(where)
  if mine.here and where == "station" then mine.moving, mine.since = false, vh.ticks()
  elseif not go(p, p.h, p.name, where == "infirmary" and furnish or nil) then return end
  mine.here = nil
  if where == "infirmary" then
    heal()
    c.bed = c.bed or vh.ticks() + BED_TIME
  end
  if where ~= "yard" then                         -- out of the yard: its stars stay behind
    if mine.clear then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", mine.ped); mine.clear = nil end
    mine.lookAt = vh.ticks() + 2000               -- the stars of the yard need a moment to go
  end
  local at = posOf(mine.ped)
  log(string.format("in the %s: %.1f, %.1f, %.1f, %d stars", where, at.x, at.y, at.z, stars()))
  if mine.day then D.arrived(where) end
end
-- The way out that moves you. How: what the log and the notice say; free: at the gate, else where you were.
local function leave(how, text, free)
  if not c or c.leaving then return end
  c.leaving = true
  vh.after(0, function()
    local mine = c
    if not mine then return end
    local clear, stars_ = mine.clear, mine.attacked
    if not go(free and GATE or mine.home, not free and mine.home.h or nil, free and "Free again" or "Back") then return end
    if clear then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", mine.ped) end
    close(how)
    if text then say(text) end
    if stars_ then                                -- "Never wanted" kept the game from giving them: an attack has its price all the same
      vh.after(600, function()
        local ped = me()
        if ped and not c and stars() < 2 then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ped, 2); log("two stars for the attack") end
      end)
    end
  end)
end
local function served(how, text) leave(how, text, not c.try) end

-- ---------------------------------------------------------------------------------------------------- the beginning
local function whyNot()
  local ped = me()
  if c then return "you are in there already" end
  if not ped or dead(ped) then return "not now" end
  if not vh.has("mission") or vh.mission() ~= false then return "not during a mission" end
  if stars() > 0 then return "not while the police are after you" end
  if not n("PED::IS_PED_ON_FOOT", ped) then return "get out of the vehicle first" end
end
local most = {n = 0, at = -1e9}                   -- how many stars there were in the last minutes
local function minutesNow()                       -- how long a sentence after an arrest is
  if cfg.length == 1 or vh.ticks() - most.at > 600000 then return cfg.minutes end
  return most.n >= 4 and 20 or most.n == 3 and 10 or 4
end
-- test: {minutes, yard} of the release test, whatever the settings say, and never with a day; from: your place, when you were brought here;
-- o: {minutes, court = the id of the court's matter}
local function begin(try, test, from, o)
  local why = whyNot()
  if why then return say(why) end
  local ped = me()
  local at = posOf(ped)
  local weapon = vh.weapon(ped)
  local total = (test and test.minutes or o and o.minutes or try and cfg.minutes or minutesNow()) * 60000
  local yard = cfg.yard
  if test then yard = test.yard end
  local here = from and flat(at, STATION) < 6 and math.abs(at.z - STATION.z) < 2      -- in the hall: no way there any more
  if not from then from = {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped)} end
  c = {try = try, ped = ped, model = modelOf(ped), home = from, here = here or nil,
       weapon = weapon and weapon ~= 0 and not UNARMED[weapon] and weapon or nil, total = total, left = total, yard = yard,
       stationTill = total - math.min(STATION_MOST, total // 3), place = "station", moving = true, prompts = {}, done = {}, calmed = {}, calms = 0, count = 0, last = vh.ticks(), tell = 0, court = o and o.court}
  if cfg.day and not test then D.begin(c) end
  log(string.format("%s: %d minutes, from %.1f, %.1f, %.1f%s", try and "a try" or "a sentence", total // 60000, from.x, from.y, from.z, here and ", you are there already" or ""))
  vh.after(0, function() if c then enter("station") end end)
  return true
end

-- ---------------------------------------------------------------------------------------------------- the day in there, and what comes after
local H = {n = n, places = PLACES, jobs = JOBS, cop = COP, unarmed = UNARMED, decide = decide, why = whyNot, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end})}
function H.begin(minutes, court) return begin(false, nil, nil, {minutes = minutes, court = court}) end
function H.running() return c ~= nil end
function H.escaped(id)                            -- one of the four ways worked
  if not c or c.leaving then return end
  if c.try then return leave("a way out, a try", "that is how it works. It was only a try") end
  c.leaving = true
  vh.after(0, function()
    local mine = c
    if not mine or not go(GATE, nil, "Outside") then return end
    close("escaped")
    A.fled(id, mine)
  end)
end
D = load(vh.read_file("day.lua"), "=day")()(vh, H, S)
A = load(vh.read_file("after.lua"), "=after")()(vh, H, S)

-- ---------------------------------------------------------------------------------------------------- things to do
local function startJob(job)
  if not c or c.moving or c.job then return end
  c.job = {of = job, till = vh.ticks() + JOB_TIME}
  hidePrompts()
end
local function jobTick(at, now)
  local j = c.job
  if j then
    if flat(at, j.of) > JOB_REACH then
      c.job = nil
      say("you walked away: it does not count")
    elseif now >= j.till then
      c.job, c.done[j.of.id], c.count = nil, true, c.count + 1
      c.left = c.left - JOB_WORTH
      log("done: " .. j.of.id .. ", " .. clockText(c.left) .. " left")
      say("20 seconds less")
    end
    return
  end
  for _, job in ipairs(JOBS[c.place]) do
    if not c.done[job.id] and not c.prompts[job.id] then
      c.prompts[job.id] = vh.prompt{text = job.text, price = "- 20 s", at = {x = job.x, y = job.y, z = job.z}, radius = 2.5, on_use = function() startJob(job) end}
    end
  end
end

-- ---------------------------------------------------------------------------------------------------- bail
local function bailPrice() return math.max(1, math.ceil(c.left / 60000)) * BAIL[cfg.bail] end
local function pay(how, price)
  if not c or c.leaving or c.paying then return end
  if c.try then return served("bail, a try", "that is how bail works. It cost nothing this time") end
  if how == "wallet" then
    local ok, why = vh.cash_take(price)
    log("bail out of the wallet, " .. price .. ": " .. tostring(why))
    if not ok then return say("bail was not paid: " .. tostring(why)) end
    vh.emit("expense", {from = ID, what = "bail", sum = price})
    return served("bail", "bail is paid, you are free")
  end
  local b = vh.bank()
  if not b then return say("the account can't be reached") end
  local ok, why = vh.bank_take(price)
  log("bail out of the account, " .. price .. ": " .. tostring(why))
  if not ok then return say("bail was not paid: " .. tostring(why)) end
  vh.emit("expense", {from = ID, what = "bail", sum = price})
  c.paying = {from = b, price = price, till = vh.ticks() + 15000}      -- booked a moment later: free when the account shows it
end
local function payTick(now)
  local p = c.paying
  local b = p and vh.bank()
  if not p then return end
  if b and b <= p.from - p.price then
    c.paying = nil
    return served("bail", "bail is paid, you are free")
  end
  if now > p.till and not p.told then
    p.told = true
    log("the account has not booked the bail in 15 s")
    say("the bank has not booked the bail yet. You are free as soon as it does")
  end
end
local function bail()
  if not c then return say("there is no sentence to pay for") end
  if c.leaving then return end
  if c.down then return say("not now, try again in a moment") end
  if c.paying then return say("the bail is on its way") end
  if c.ask then vh.note_close(c.ask) end
  local price, options = bailPrice(), nil
  if c.try then options = {{id = "wallet", text = "A try: free of charge", right = "$0"}}
  else
    local cash, bank = vh.cash() or 0, vh.has("bank_take") and vh.bank() or 0
    options = {
      {id = "wallet", text = "Out of the wallet", right = "$" .. price, why = price > 20000 and "Too much for the wallet" or cash < price and "Not enough cash" or nil},
      {id = "bank", text = "Out of the account", right = "$" .. price, why = bank - 1 < price and "Not enough in the account" or nil},
    }
  end
  local mine = c
  c.ask = decide{title = "Bail", text = "Pay and go free now?", note = "This is real money of your game.", options = options, confirm = "Pay", cancel = "Stay",
    on_answer = function(id)
      if c ~= mine then return end
      c.ask = nil
      if id == "wallet" or id == "bank" then pay(id, price) end       -- the price that was asked, also when a minute has passed
    end}
  if not c.ask then say("not now, try again in a moment") end
end

-- ---------------------------------------------------------------------------------------------------- while it runs
local function guards(ped, now)                   -- true: they came
  if now < (c.lookAt or 0) then return false end
  c.lookAt = now + 500
  local level, near, all, hurt = stars(), guardNear(ped)
  if level == 0 and not hurt then
    -- whoever is attacked is in a fight as well: without stars only a shot, or one of them hurt by you, makes it yours
    if near then c.lookAt = now + 200 end
    if not (near and now - (c.shot or -99999) <= 5000) and calm(ped, all) then return false end
  end
  if level == 0 and not near and not hurt then return false end
  local after = (now - (c.since or now)) / 1000
  c.guardsAt = now
  log(string.format("the guards came after %.1f s in the %s: %d stars, nearest who fights you %s", after, c.place, level, near and string.format("%.0f m", near) or "none"))
  if c.place == "yard" then
    vh.store.set("yard", string.format("the guards came after %.0f s", after))
    c.yardShut, c.clear = true, true
    say("the guards want you out of the yard. Back to the station")
    vh.after(0, function() if c and not c.leaving and not c.down then enter("station") end end)
  else                                            -- you attacked somebody: the stars are yours. Else they are not
    c.clear = not hurt and now - (c.shot or -99999) > 5000 and (c.calms > 0 or now - (c.fought or -99999) > 5000)
    c.attacked = not c.clear
    leave(c.clear and "the officers came for no reason" or "you attacked somebody", c.clear and "something went wrong, you are back" or "you started a fight. That is not how you serve a sentence")
  end
  return true
end
local function line(now)
  local left, mid, warn = HEADS[c.place], "Walk to a symbol to shorten it", false
  if c.down then left, mid = "Prison", "You will wake up in the infirmary"
  elseif c.place == "infirmary" then mid = c.bed and "You are looked after, " .. math.max(1, math.ceil((c.bed - now) / 1000)) .. " s" or "" end
  if c.job then left, mid = c.job.of.doing, math.max(1, math.ceil((c.job.till - now) / 1000)) .. " s, stay here"
  elseif c.outAt then mid, warn = "Go back, or you are brought back", true
  elseif c.paying then mid = "The bail is on its way"
  elseif c.day and not c.down and c.place ~= "infirmary" then
    local a, b, w = D.line(c, now)
    if a then left, mid, warn = a, b, w end
  elseif c.day and c.day.way then left, mid, warn = D.line(c, now) end
  vh.task_line("custody", {left = left, mid = mid, right = clockText(c.left), progress = math.max(0, math.min(1, 1 - c.left / c.total)), warn = warn})
end
-- Death in there. The game does what it always does then: dark, its hospital, its charge, its save. Only when all of that is over
-- (light again, and the time it needs to save) you are taken over: into the infirmary, and the sentence goes on.
local function byGuards(ped)
  local who = n("PED::GET_PED_SOURCE_OF_DEATH", ped)
  if who and who ~= 0 and n("ENTITY::DOES_ENTITY_EXIST", who) and n("ENTITY::IS_ENTITY_A_PED", who) then return n("PED::GET_PED_RELATIONSHIP_GROUP_HASH", who) == COP end
  return c.place == "yard" and vh.ticks() - (c.guardsAt or -99999) < 15000
end
local function tellAll(now)
  if now < c.tell then return false end
  c.tell = now + 3000
  vh.emit("custody", {on = true, place = c.down and "infirmary" or c.place})
  vh.emit("event_running", {id = ID})
  return true
end
local function fall(ped)
  if c.down then c.down.calm = nil; return end
  if c.leaving then return close("death on the way out", true) end
  local guard = byGuards(ped)
  hidePrompts()
  D.moved()
  if c.ask then vh.note_close(c.ask); c.ask = nil end
  rowsBack(c.rows)
  c.rows = nil
  strip(c)
  if guard then
    c.yardShut = true
    if c.place == "yard" then vh.store.set("yard", "the guards killed you") end
  end
  calmBack(c)
  c.way = (c.way or 0) + 1                        -- a way that was going on is over
  c.moving, c.job, c.bed, c.outAt, c.clear, c.tell = true, nil, nil, nil, guard, 0
  c.falls = (c.falls or 0) + 1
  c.down = {at = vh.ticks(), clock = calendar()}
  remember()
  vh.dim(0, 300)
  log(string.format("death %d in the %s, %s, %s left: waiting for the game to bring you back", c.falls, c.place, guard and "by guards" or "not by guards", clockText(c.left)))
end
local pickUp
local function downTick(now, ped)
  local d = c.down
  tellAll(now)
  line(now)
  if now - d.at > DOWN_MOST then return close("the game did not bring you back in three minutes", true) end
  if not ped or dead(ped) or dark() then d.calm = nil; return end
  if modelOf(ped) ~= c.model then return close("another character", true) end
  if calendar() < d.clock then                    -- an older save was loaded instead
    close("a load", true)
    vh.after(3000, pickUp)
    return
  end
  if vh.mission() == true then return close("a mission began") end
  c.ped = ped
  if not d.calm then
    d.calm = now
    local at = posOf(ped)
    log(string.format("alive again after %.1f s at %.1f, %.1f, %.1f", (now - d.at) / 1000, at.x, at.y, at.z))
  end
  if now - d.calm >= 2000 and not d.dim then
    d.dim = true
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    vh.dim(1, 800, SICKBAY.name)
  end
  if now - d.calm < SAVED then return end
  c.down = nil
  if d.stop then return leave("stopped", "you are back where you were") end
  vh.after(0, function() if c and not c.leaving and not c.down then enter("infirmary") end end)
end
local function custodyTick()
  local now, ped = vh.ticks(), me()
  local step = math.max(0, math.min(1000, now - c.last))
  c.last = now
  if c.down then return downTick(now, ped) end
  if ped ~= c.ped then return close("another character or a load", true) end
  if dead(ped) then return fall(ped) end
  if tellAll(now) and not c.leaving and vh.mission() == true then return leave("a mission began", "a mission began, you are back") end
  if n("PED::IS_PED_SHOOTING", ped) then c.shot = now end
  if n("PED::IS_PED_IN_MELEE_COMBAT", ped) then c.fought = now end
  local held = vh.weapon(ped)
  if held and held ~= 0 and not UNARMED[held] then
    n("WEAPON::SET_CURRENT_PED_WEAPON", ped, 0x5595784F, true, 0, false, false, 0)
  end
  if c.moving or c.leaving then return line(now) end
  local at, p = posOf(ped), place(c.place)
  local off = flat(at, p)
  if off > FAR then return close("something else moved you away") end
  if guards(ped, now) then return end
  payTick(now)
  if c.leaving then return end
  if off > p.reach or math.abs(at.z - p.z) > 8 then
    c.outAt = c.outAt or now
    if now - c.outAt > 5000 then
      c.outAt = nil
      log(string.format("%.0f m away: brought back", off))
      vh.after(0, function() if c and not c.leaving and not c.down then enter(c.place) end end)
      c.moving = true
      return
    end
  else c.outAt = nil end
  c.left = c.left - step
  if c.day then D.tick(c, at, now, step) else jobTick(at, now) end
  if not c or c.leaving then return end
  if c.place == "yard" and now - c.since > 20000 and not c.held then
    c.held = true
    log("the yard: 20 s without guards")
  end
  if c.left <= 0 and not (c.paying and not c.paying.told) then
    if c.place == "yard" then vh.store.set("yard", string.format("quiet for %.0f s", (now - c.since) / 1000)) end
    return served("served", c.try and "that was it. You are back where you were" or "you have served your sentence")
  end
  if c.place == "infirmary" and now >= (c.bed or now) then
    heal()
    c.bed, c.moving = nil, true
    c.stationTill = math.min(c.stationTill, c.left - STATION_AGAIN)
    log("fit again, " .. clockText(c.left) .. " left")
    vh.after(0, function() if c and not c.leaving and not c.down then enter("station") end end)
    return
  end
  if c.day and c.place ~= "infirmary" then        -- where the day wants you
    local to = D.wants(c)
    if to ~= c.place and not c.day.way then
      c.moving = true
      vh.after(0, function()
        if not c or c.leaving or c.down then return end
        enter(to)
        if c and to == "yard" and c.yardShut and c.place ~= "yard" then c.moving = false end
      end)
      return
    end
  elseif c.place == "station" and c.yard and not c.yardShut and not c.job and c.left <= c.stationTill then
    c.moving = true
    vh.after(0, function()
      if not c or c.leaving or c.down then return end
      enter("yard")
      if c and c.yardShut then c.moving = false end
    end)
    return
  end
  line(now)
end
local canDraw = vh.has("draw_icon") and vh.has("world_to_screen")
vh.on_frame(function()
  if not c or c.moving or c.job or not canDraw then return end
  for _, job in ipairs(c.day and (c.place == "infirmary" and {} or D.points()) or JOBS[c.place]) do
    if not c.done[job.id or 0] then
      local x, y = vh.world_to_screen(job.x, job.y, job.z + 1.2)
      if x and x > 0.03 and x < 0.97 and y > 0.06 and y < 0.94 then vh.draw_icon(job.icon, x, y, 0.032, 0xFFFFFFE6, 0x1F6FB4E6) end
    end
  end
end)

-- ---------------------------------------------------------------------------------------------------- the arrest
local WATCH = {
  {"IS_PLAYER_BEING_ARRESTED", function(p) return n("PLAYER::IS_PLAYER_BEING_ARRESTED", p, true) == true end},
  {"IS_PLAYER_BEING_ARRESTED_C7F3", function() return n("PLAYER::IS_PLAYER_BEING_ARRESTED_C7F3") == true end},
  {"IS_PED_BEING_ARRESTED", function(p) local v = n("TASK::IS_PED_BEING_ARRESTED", p); return v == true or type(v) == "number" and v ~= 0 end},
  {"IS_PED_CUFFED", function(p) return n("TASK::IS_PED_CUFFED", p) == true end},
}
local was, starsAt, arrest = {}, -99999, nil      -- what each answered last; when there were stars; the arrest that is going on
local before                                      -- place and money while the screen was still light
local function ask()
  if question or not cfg.ask then return end
  if whyNot() then return log("not asked: " .. whyNot()) end
  question = decide{title = "Prison", text = "You were arrested. Do you want to serve a short sentence in Hamlet? You can stop at any time.",
    note = "It costs nothing. Only bail does, and you are asked first.",
    options = {{id = "go", text = "Serve the sentence", right = string.format("%d min", minutesNow())}, {id = "no", text = "Go free"}}, confirm = "Confirm", cancel = "Go free", seconds = 45,
    on_answer = function(id, why)
      question = nil
      log("the answer: " .. tostring(id or why))
      if id == "go" then begin(false) end
    end}
end
-- Police Supremacy: you gave yourself up (event "prison_offer" {from, fine, home}). The same question with the fine as the other way
-- out; the answer is "prison_answer" {yes}. Every way but your yes means the fine, and it is given exactly once. home: where you gave up,
-- when a patrol car has brought you here meanwhile.
local offered = 0
local function offer(fine, home)
  offered = offered + 1
  local mine = offered
  local function answer(yes, why)
    if mine ~= offered then return end           -- a load came between, or this part was switched off
    offered = offered + 1
    log("you gave yourself up: " .. (yes and "a sentence" or "the fine, " .. why))
    vh.emit("prison_answer", {yes = yes})
  end
  if not cfg.ask then return answer(false, "not asked") end
  vh.after(1200, function()                       -- the stars need a moment to go
    if mine ~= offered then return end
    local why = question and "another question is open" or whyNot()
    if why then return answer(false, why) end
    question = decide{title = "Prison", text = "You gave yourself up. Do you want to serve a short sentence in Hamlet instead of the fine? You can stop at any time.",
      note = "The sentence costs nothing. Only bail does, and you are asked first.",
      options = {{id = "fine", text = "Pay the fine", right = "$" .. fine}, {id = "go", text = "Serve the sentence", right = string.format("%d min", minutesNow())}}, confirm = "Confirm", cancel = "Pay the fine", seconds = 45,
      on_answer = function(id, how)
        question = nil
        if id ~= "go" then return answer(false, "your answer: " .. tostring(id or how)) end
        begin(false, nil, home)
        answer(c ~= nil, "it could not begin")
      end}
    if not question then answer(false, "the question could not be shown") end
  end)
end
vh.on("prison_offer", function(_, v)
  if type(v) ~= "table" then return end
  local h = type(v.home) == "table" and v.home or {}
  local x, y, z = tonumber(h.x), tonumber(h.y), tonumber(h.z)
  offer(math.max(0, math.floor(tonumber(v.fine) or 0)), x and y and z and {x = x, y = y, z = z, h = tonumber(h.h)} or nil)
end)
local function noOffer()                          -- a load or the switch: that question is over, unanswered
  offered = offered + 1
  if question then vh.note_close(question); question = nil end
end
-- City services takes you to the station as a scene (event "own_arrest_state"): its cuffs are none of the game's. It says so every three
-- seconds. Only when the game's own arrest comes in between, the watch looks again at once.
local sceneTill = -99999
vh.on("own_arrest_state", function(_, v)
  if type(v) ~= "table" then return end
  if v.state == "over" and v.how == "game" then
    sceneTill = -99999
    for i = 1, #WATCH do was[i] = false end
  elseif v.state == "refused" then sceneTill = -99999
  else sceneTill = vh.ticks() + (v.state == "over" and 3000 or 8000) end
end)
local function watchTick()
  local ped, now = me(), vh.ticks()
  if not ped or dead(ped) then arrest, starsAt = nil, -99999; return end
  if now < sceneTill then
    for i, w in ipairs(WATCH) do was[i] = w[2](ped) end
    arrest, starsAt, before = nil, -99999, {at = posOf(ped), money = money()}
    return
  end
  local hit
  for i, w in ipairs(WATCH) do
    local v = w[2](ped)
    if v and was[i] == false then hit = hit or w[1] end      -- what is true from the start says nothing
    was[i] = v
  end
  local black = dark()
  local level = stars()
  if level > 0 then
    starsAt = now
    if level >= most.n or now - most.at > 600000 then most.n = level end
    most.at = now
  end
  if not black and not arrest then before = {at = posOf(ped), money = money()} end
  if not hit and black and not arrest and now - starsAt < 30000 and vh.mission() == false then hit = "the dark screen" end
  if hit and not arrest then
    arrest = {by = hit, start = now, calm = now, from = before or {at = posOf(ped)}, at = posOf(ped), inside = c ~= nil}
    log("arrest seen by " .. hit)
    if c and hit ~= "the dark screen" then close("a real arrest") end
  end
  local a = arrest
  if not a then return end
  a.black = a.black or black
  if black or was[1] or was[2] or was[3] or was[4] or stars() > 0 then a.calm = now end
  local at = posOf(ped)
  if flat(at, a.at) > 50 then a.jump = true end   -- set down elsewhere, not walked
  a.at = at
  local moved, less = flat(at, a.from.at), nil
  local cash = money()
  if cash and a.from.money then less = cash < a.from.money end
  -- the game saves about eight seconds after it lets you go: ask after that
  if now - a.calm >= 12000 then
    arrest = nil
    local sure = a.by ~= "the dark screen" and (a.black or a.jump) or a.black and moved > 50 and less ~= false
    log(string.format("the arrest is over: by %s, dark %s, moved %.0f m, money less %s: %s", a.by, tostring(a.black == true), moved, tostring(less), not sure and "it was none" or a.inside and "from inside the prison, no question" or "asking"))
    if sure and not a.inside then starsAt = -99999; ask() end
  elseif now - a.start > 180000 then arrest = nil; log("the arrest did not come to an end in three minutes") end
end

-- A place left open by a game that ended or loaded in between: from inside the prison you are taken home, else it is forgotten.
pickUp = function()
  local o = vh.store.get("open", nil)
  if c or type(o) ~= "table" then return end
  local ped = me()
  if not ped or dead(ped) then return end
  local again = o.session == tostring(vh.session())
  if again then rowsBack(o.rows); o.rows = {}; vh.store.set("open", o) end
  if o.model ~= modelOf(ped) then
    if not again then vh.store.delete("open") end
    return
  end
  local at = posOf(ped)
  vh.store.delete("open")
  if type(o.x) ~= "number" or type(o.y) ~= "number" or type(o.z) ~= "number" then return end
  if flat(at, STATION) > 60 and flat(at, SICKBAY) > 40 and flat(at, YARD) > 300 or vh.mission() == true then return end
  log("found in the prison without a sentence: taken home")
  c = {try = true, ped = ped, model = o.model, home = {x = o.x, y = o.y, z = o.z, h = tonumber(o.h)}, total = 60000, left = 60000, place = "station", moving = true,
       prompts = {}, done = {}, calmed = {}, calms = 0, count = 0, last = vh.ticks(), tell = 0}
  leave("taken home", "you are back where you were")
end
vh.on("player_spawned", function()
  arrest, starsAt, before = nil, -99999, nil
  noOffer()
  if c and c.down then return vh.emit("hospital_bill", {amount = 0}) end     -- downTick goes on; the infirmary is free
  if c then close("a load", true) end
  vh.after(3000, pickUp)
end)
vh.on("player_died", function()
  arrest, starsAt = nil, -99999
  if c then fall(c.ped) end
end)
-- The release test (menu/custody_probe.inc). try and sentence {minutes, yard}: a course as long as it says, without cost or a real
-- one; job: use the thing you stand at; yard and station: go there now, and stay until told; bail: ask; answer {value}: the open question.
vh.on("custody_test", function(_, v)
  if type(v) ~= "table" then return end
  if v.act == "try" or v.act == "sentence" then return begin(v.act == "try", {minutes = math.max(1, math.min(10, tonumber(v.minutes) or 3)), yard = v.yard ~= false}) end
  if v.act == "answer" then
    local p = panel
    if not p then return log("the test's answer finds no question") end
    p.answer(v.value ~= "" and v.value or nil, "the release test")
    return vh.note_close(p.id)
  end
  if not c then return end
  if v.act == "bail" then return bail() end
  if c.moving or c.leaving then return end
  if v.act == "yard" then
    if c.yardShut then return log("the yard is closed for this sentence") end
    c.yard, c.stationTill = true, c.left
  elseif v.act == "station" then
    c.yard, c.moving = false, true
    vh.after(0, function() if c and not c.leaving and not c.down then enter("station") end end)
  elseif v.act == "job" then
    for _, job in ipairs(JOBS[c.place]) do
      if not c.done[job.id] and flat(posOf(c.ped), job) < 2.5 then return startJob(job) end
    end
  end
end)
vh.after(3000, pickUp)
vh.every(250, function()
  watchTick()
  if c then custodyTick() end
end)
vh.every(1000, function() if not c and not arrest and vh.ticks() > sceneTill then A.tick(vh.ticks()) end end)
local function atOnce()                           -- nothing may wait here: home at once
  noOffer()
  local mine = c
  if not mine then return end
  local ped = me()
  if ped and ped == mine.ped and not dead(ped) and not (mine.down and dark()) then put(ped, mine.home, mine.home.h) end
  close("switched off")
end
vh.on_stop(function() atOnce(); A.hide() end)

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("Prison")
page:info("In testing, a first stage: an arrest can lead to a short sentence in Hamlet, if you say yes.")
page:help("A sentence is a day in there: roll call, breakfast, work, yard, dinner and lock-up, ten real minutes from morning to evening by the prison's own clock. The rooms of the prison are not proven yet, so everything indoors is the hall of the police station.")
page:section("Now")
page:status("Sentence", function() return c and clockText(c.left) .. " left, " .. (c.down and "on the way to the infirmary" or NAMES[c.place]) or "none" end)
page:status("The yard last time", function() return tostring(vh.store.get("yard", "not seen yet")) end)
page:status("Bail right now", function() return c and (c.try and "$0, a try" or "$" .. bailPrice()) or "-" end)
page:action("Pay bail", bail)
page:action("Stop it: back to where I was", function()
  if not c then return say("there is no sentence") end
  if c.leaving and c.moving then return end
  if c.down then
    c.down.stop = true
    return say("the game has to bring you back first, then you are where you were")
  end
  c.leaving = false
  leave("stopped", "you are back where you were")
end)
page:action("Try it", function() begin(true) end)
page:action("Try it: a whole day", function() begin(true, nil, nil, {minutes = 10}) end)
page:help("The whole course without an arrest: station, yard, things to do. Bail is free of charge, and at the end you are back where you were.")
page:section("The day in there")
page:status("The day", function() return c and c.day and "Day " .. D.dayNo() .. ", " .. D.words() or "-" end)
page:status("Conduct and respect", function() return c and c.day and c.day.conduct .. " and " .. c.day.respect .. " of 100" or "-" end)
page:status("Earned in there", function() return c and c.day and "$" .. c.day.wage .. ", " .. c.day.offs // 1000 .. " s less" or "-" end)
page:status("The alarm", function() return c and c.day and ({[0] = "quiet", "a warning", "a search", "everybody in"})[c.day.alarm] or "-" end)
page:help("Good conduct takes time off with every part of the day, a third of the sentence at most. Respect decides how much somebody dares.")
page:section("Afterwards")
page:status("On probation", function() local p = A.my.prob; return p and string.format("%d days left, %d of 2 reports, %d breaches", math.max(0, p.till - S.day()), p.reports, p.breaches) or "none" end)
page:action("Way to the nearest police station", function() local p = me(); if p then A.guide(posOf(p)) end end)
page:action("End the probation now", function() if A.my.prob then A.endProbation("probation is over, because you wanted it") else say("there is no probation") end end)
page:status("Sentence of the court", function() local q = A.my.due; return q and q.minutes .. " min, until tomorrow evening" or "none" end)
page:action("Begin the sentence of the court", function() A.serve() end)
page:help("The part Record and court can send you here. Begin it within a day of the game, else there is a warrant.")
cfg = page:settings({
  {id = "ask", label = "Ask after an arrest", section = "Settings", default = true, help = "A question, never by itself, also when you give yourself up to Police Supremacy. Off: only Try it."},
  {id = "minutes", label = "Sentence", min = 1, max = 10, step = 1, default = 3, unit = "min", help = "Minutes of play. The clock and the save are not touched. Meanwhile Never wanted and Police ignore you (Wanted) are on, and as they were afterwards."},
  {id = "length", label = "Length after an arrest", options = {"As set above", "By the stars"}, default = 1, help = "By the stars: one or two are 4 minutes, three are 10, more are 20."},
  {id = "day", label = "A day with roll call, work and yard", default = true, help = "Off: the short course of before, station and yard with things to do."},
  {id = "yard", label = "The yard too", default = true, help = "After the police station. Off: the station only."},
  {id = "bail", label = "Bail for each minute left", options = {"$250", "$500", "$1,000", "$2,500"}, default = 2, help = "Real money of your game, out of the wallet or the account. You are asked first."},
  {id = "people", label = "A guard and inmates", default = true, help = "Three people at most, with the ones of all other mods."},
  {id = "bully", label = "The bully", options = {"Never", "Rarely", "Ordinary"}, default = 2, help = "Rarely: once a day in there at most, ordinary: twice. He wants money. There are always four ways out: call the guard, pay, stand firm, walk away."},
  {id = "probation", label = "Probation afterwards", default = true, help = "After ten minutes or more, or a sentence of the court: three to six days of the game with rules. You can end it on this page."},
  {id = "crowd", label = "More people in the yard", section = "In testing", default = false, help = "How many the game stands has not been measured. Off: two inmates and the guard."},
  {id = "crowd_n", label = "How many", min = 4, max = 12, step = 1, default = 6},
  {id = "escape", label = "Ways out of the prison", default = false, help = "Over the fence, in the laundry van, through a paid door, out of the infirmary. You are asked first: if it works, there is a warrant and three stars."},
  {id = "grudge", label = "An old enemy looks for you", default = false, help = "Whoever you made an enemy in there may come to you once in the week after."},
})
page:section("Keys")
page:key("bail", "Pay bail", nil, bail)
