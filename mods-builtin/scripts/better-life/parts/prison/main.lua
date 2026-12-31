-- Prison: a short sentence after an arrest, in the prison the game's world has (Hamlet). Built-in mod of VINCO (PolyForm Noncommercial 1.0.0).
-- In testing, first stage. Nothing is built, and the police stay as they are for everybody else.
--   the arrest      told by the game's own answers (IS_PLAYER_BEING_ARRESTED and three more). Which of them speaks in a real arrest
--                   is not measured yet; without any, a dark screen soon after stars that leaves you elsewhere with less money counts
--   the question    a panel, once the game has let you go and saved. Only a yes starts a sentence. Gave yourself up to Police Supremacy as
--                   a scene (City services)? Then you stand in the hall already when it comes. Its cuffs are not taken for a real arrest
--   the intake      in testing: the real rooms of the same station, upstairs, with an officer of ours who writes you down (stationroom.lua,
--                   inside.lua). Does the game not let you in or does nobody hold there, it begins in the hall as before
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
-- Clothes are not touched. Your weapons are written down at the intake (guns.txt) and stay in your bag: only the hand is empty. The game can
-- take a gun away, but nobody has seen that it gives the same one back. At the end you hear what is yours again, and the log what is missing.
-- Events: "custody" {on, place} every three seconds, and "event_running" {id} so that the street and the traffic keep still.
-- "hospital_bill" {amount = 0} when you come back to life in custody: Injuries and Hardcore leave their own bills out.

local ID = "prison"
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local W = load(vh.read_file("window.lua"), "=window")()(vh)
local STATION = {x = -2654.6, y = -3530.5, z = 10.4, reach = 25, name = "Hamlet police station"}
local YARD = {x = -2789.4, y = -2888.6, z = 12.1, reach = 55, name = "Hamlet prison yard"}   -- open ground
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

local cfg = {ask = true, intake = true, holding = true, rooms = true, minutes = 3, yard = true, bail = 2, day = true, length = 1, people = true, bully = 2, probation = true, crowd = false, crowd_n = 6, escape = false, grudge = false}
local D, A                                        -- day.lua and after.lua, loaded further down
local c                                           -- the sentence that runs, or nil
local question                                    -- the panel that asks after an arrest
local panel                                       -- the open question, whichever: {id, answer}

local function n(name, ...) return vh.native(name, ...) end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function posOf(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function dead(e) return n("ENTITY::IS_ENTITY_DEAD", e) end
local function stars(p) p = p or me(); return p and n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0 end      -- p: whoever asked knows the player already
local function log(text) vh.log("prison: " .. text) end
local R = load(vh.read_file("stationroom.lua"), "=stationroom")()(vh, {n = n, S = S, I = load(vh.read_file("inside.lua"), "=inside")(), id = ID, log = log})      -- the rooms of the police station
local C, X                                        -- the cell of the station (holding.lua); whoever you hit (struck.lua): loaded further down
local G = load(vh.read_file("house.lua"), "=house")()(vh, ID)      -- cell, canteen and workshop, from Shops and counters
local function say(text) vh.notify("Prison: " .. text) end
local function clockText(ms) local s = math.max(0, math.ceil(ms / 1000)); return string.format("%d:%02d", s // 60, s % 60) end
local function modelOf(p) return string.format("%X", vh.model_key(p) or 0) end
local PLACES = {station = STATION, yard = YARD, infirmary = SICKBAY}
-- The cell block of the game at Hamlet, beside the yard: a cell of six and the day room with its tables. Lit and furnished by the game; the floor at
-- the first place was measured on 2026-12-26 and 27, the others were read from the map. Its guards give stars to whoever has no sentence (seen), so
-- only with the menu's rows on. Before the rooms of Shops and counters, which stay for when it does not load or the guards want you out.
local BLOCK = {floor = 11.4, rooms = load(vh.read_file("inside.lua"), "=inside")()(vh, {n = n, log = log}),
  cell = {x = -2783.7, y = -2924.6, z = 12.4, h = math.pi, reach = 5.5, spots = {bed = {-2784.2, -2925.4, 0}, door = {-2783.6, -2923.3, 0}}},
  canteen = {x = -2777.4, y = -2923.8, z = 12.4, h = -math.pi / 2, reach = 9, spots = {table = {-2776.3, -2925.7, -math.pi / 2}, mate = {-2774.1, -2925.7, math.pi / 2},
    other = {-2773.0, -2923.4, 0}, guard = {-2771.3, -2921.9, math.pi / 2}}}}
local NAMES = {station = "police station", yard = "prison yard", infirmary = "infirmary"}
local HEADS = {station = "Police station", yard = "Prison yard", infirmary = "Infirmary"}
local function place(p) return p == "station" and c and c.house or PLACES[p] end      -- c.house: {id, x, y, z, reach, name, spots}, a room of the prison instead of the hall
local function dark() return n("CAM::IS_SCREEN_FADED_OUT") or n("CAM::IS_SCREEN_FADING_OUT") or n("DLC::GET_IS_LOADING_SCREEN_ACTIVE") end
local function calendar()                         -- minutes that only ever grow in one game: less than before means an older save
  return (((n("CLOCK::GET_CLOCK_YEAR") or 0) * 12 + (n("CLOCK::GET_CLOCK_MONTH") or 0)) * 31 + (n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 0)) * 1440 +
    (n("CLOCK::GET_CLOCK_HOURS") or 0) * 60 + (n("CLOCK::GET_CLOCK_MINUTES") or 0)
end
-- A question as a window (window.lua; a panel where that cannot come), answered once: by you, or by the release test (event "custody_test").
local function decide(spec)
  local answer, done = spec.on_answer, false
  spec.on_answer = function(...)
    if done then return end
    done, panel = true, nil
    answer(...)
  end
  local id, why = W.decide(spec)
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
local function rowsOn(of)                         -- true: both rows are on; the ones that were off are noted. of: a sentence, or the question before it
  local c = of or c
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
-- You stand in the hall and are asked: City services has given its rows back by then, and officers went for you there after 20 s (2026-12-22).
-- Held until the answer, noted in the store for a game that ends meanwhile. on: false gives them back.
local held                                        -- {rows}
local function hold(on)
  if on and not held then
    held = {}
    if not rowsOn(held) then rowsBack(held.rows) held = nil return log("the question without the menu's rows: they cannot be used") end
    vh.store.set("held", held.rows)
  elseif not on and held then
    rowsBack(held.rows)
    held = nil
    vh.store.delete("held")
  end
end
do                                                -- the game ended while you were asked
  local rows = vh.store.get("held", nil)
  if type(rows) == "table" then vh.store.delete("held") vh.after(1000, function() if not held and not c then rowsBack(rows) end end) end
end
-- What you carry, for the list of the intake.
local arms = {list = {}}
for key, name in ("\n" .. (vh.read_file("guns.txt") or "")):gmatch("\n(0x%x+)|([^\r\n]+)") do arms.list[#arms.list + 1] = {math.tointeger(tonumber(key)), name} end
function arms.look(ped)
  local got = {}
  for _, g in ipairs(arms.list) do if n("WEAPON::HAS_PED_GOT_WEAPON", ped, g[1], 0, false) == true then got[#got + 1] = g end end
  return got
end
function arms.words(got)                          -- "Klose K17, Duke 1922 and 3 more"
  local names = {}
  for i = 1, math.min(#got, 3) do names[i] = got[i][2] end
  if #got > 3 then return table.concat(names, ", ") .. " and " .. #got - 3 .. " more" end
  return #names > 1 and table.concat(names, ", ", 1, #names - 1) .. " and " .. names[#names] or names[1]
end
function arms.back(was)                           -- they are yours again
  if not was.guns or #was.guns == 0 or not was.listed then return end
  local lost = {}
  for _, g in ipairs(was.guns) do if n("WEAPON::HAS_PED_GOT_WEAPON", was.ped, g[1], 0, false) ~= true then lost[#lost + 1] = g end end
  log(string.format("weapons: %d written down, %d missing afterwards%s", #was.guns, #lost, #lost > 0 and ": " .. arms.words(lost) or ""))
  if #lost == 0 then say("your weapons are yours again: " .. arms.words(was.guns)) end
end
local function put(ped, at, h)
  n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = at.x, y = at.y, z = at.z})
  n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = at.x, y = at.y, z = at.z}, false, false, false, 0.0)
  if h then n("ENTITY::SET_ENTITY_HEADING", ped, h) end
end
local function remember()                         -- for a game that ends or loads while you are in there
  vh.store.set("open", {x = c.home.x, y = c.home.y, z = c.home.z, h = c.home.h, model = c.model, session = tostring(vh.session()), rows = c.rows or {}})
  if c.court and A then A.noted(c.left) end       -- and how much of the court's sentence is left
end
local function hidePrompts()
  for id, note in pairs(c.prompts) do vh.note_close(note); c.prompts[id] = nil end
end
local fineBill = load(vh.read_file("billed.lua"), "=billed")()(vh)
local function strip(of)                          -- bed, screen and medic go
  for _, e in ipairs(of.room or {}) do vh.delete(e) end
  of.room = nil
end
local FREE = {served = "free", ["bail"] = "free", escaped = "escaped"}      -- how it ended, for what comes after; a load brings an older save, so nothing does
-- A sentence you chose instead of a fine, and then left by your own doing: the part of the fine that was not served is asked for after all.
-- A mission that begins is not your doing in this sense: nothing of the story is held against you.
local OWN = {stopped = true, ["switched off"] = true, ["you attacked somebody"] = true}
-- The end of a sentence, all but the place: works at once and without waiting, so vh.on_stop may use it. keep: the place you
-- came from stays noted, because somebody else is played now or a load brought you here.
local function close(why, keep)
  local was = c
  if not was then return end
  hidePrompts()
  C.stop()
  local inside = D.over()
  if was.house then was.house = nil; BLOCK.rooms.unload(); G.drop() end
  if was.ask then W.close(was.ask) end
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
    if not keep and not dead(was.ped) then arms.back(was) end
  end
  if keep then
    local open = vh.store.get("open", nil)
    if type(open) == "table" then open.rows = {}; vh.store.set("open", open) end
  else vh.store.delete("open") end
  vh.emit("custody", {on = false})
  log(string.format("over: %s, %s of %s left, %d things done", why, clockText(was.left), clockText(was.total), was.count))
  if was.court then A.court(was, FREE[why] ~= nil) end
  if was.fine and OWN[why] and not keep then
    local rest = math.ceil(was.fine * math.max(0, math.min(was.total, was.left)) / was.total)
    if rest > 0 then
      log(string.format("the sentence stood for a fine of %d: %d of it is asked for", was.fine, rest))
      say("you did not serve it to the end: $" .. rest .. " of the fine is asked for after all")
      vh.emit("offence", {id = "prison:fine:" .. S.minute(), from = ID, what = "a sentence not served", grade = 1, seen = "officer", evidence = 100, fine = rest, area = "Hamlet", day = S.day()})
      if vh.better and vh.better.running and not vh.better.running("police-supremacy") then fineBill{from = "Police", what = "a sentence not served", amount = rest, kind = "fine", t = S.minute()} end      -- else that part asks for it
    end
  end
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
  if mine.house then mine.house = nil; BLOCK.rooms.unload(); G.drop() end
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
-- A room of the prison for this part of the day, instead of the hall. False: there is none, or it does not work; then none is tried again this time.
local function intoBlock(mine, id)                -- the real one. True: in it, or something else came between; nil: not there, and it is still dark
  local b, bad = BLOCK[id], nil
  if not b or mine.blockShut then return nil end
  strip(mine)
  local done = go(b, b.h, D.ROOMS[id].name, function(_, on)
    n("ENTITY::FREEZE_ENTITY_POSITION", mine.ped, true)
    local room, why = BLOCK.rooms.load(b, on)
    if why == "stopped" then return false end
    if room then
      put(mine.ped, b, b.h)
      n("ENTITY::FREEZE_ENTITY_POSITION", mine.ped, false)
      if not on(900) then return false end
      local inside, z = BLOCK.rooms.room(mine.ped), posOf(mine.ped).z
      if inside == 0 or math.abs(z - b.z) > 0.6 then why = string.format("no floor, at %.1f", z) end
    end
    if not room or why then
      bad = true
      n("ENTITY::FREEZE_ENTITY_POSITION", mine.ped, true)
      log("the cell block of the game: " .. tostring(why))
      return false
    end
    local spots = {}
    for name, p in pairs(b.spots) do spots[name] = {x = p[1], y = p[2], z = BLOCK.floor, h = p[3]} end
    mine.house = {id = id, x = b.x, y = b.y, z = b.z, reach = b.reach, name = D.ROOMS[id].name, spots = spots, real = true}
    return true
  end)
  if done or not bad then return true end
  mine.blockShut = true
  BLOCK.rooms.unload()
  return nil
end
local function intoRoom(mine, id)
  if intoBlock(mine, id) then return true end
  if mine.house and mine.house.real then BLOCK.rooms.unload() end      -- on to a room of Shops and counters: the block may go
  mine.way = (mine.way or 0) + 1
  local way = mine.way
  mine.moving, mine.job = true, nil
  hidePrompts()
  D.moved()
  calmBack(mine)
  strip(mine)
  local ok, why, spots = G.enter(id, {text = D.ROOMS[id].name})
  if c ~= mine or mine.way ~= way or mine.leaving or mine.down then if ok and not (c == mine and mine.house) then G.drop() end return true end
  if not ok then
    mine.house, mine.roomsShut = nil, true
    log("no room of the prison: " .. tostring(why) .. ". The hall is there")
    return false
  end
  n("ENTITY::FREEZE_ENTITY_POSITION", mine.ped, false)
  local at = posOf(mine.ped)
  mine.house = {id = id, x = at.x, y = at.y, z = at.z, reach = 16, name = D.ROOMS[id].name, spots = spots}
  mine.moving, mine.since, mine.outAt = false, vh.ticks(), nil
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
  local room = where == "station" and mine.day and cfg.rooms and not mine.roomsShut and D.room() or nil
  local there = room and intoRoom(mine, room)
  if there and not (c == mine and mine.house) then return end      -- something else came between
  local p = place(where)
  if there then                                   -- in a room of the prison
  elseif mine.here and where == "station" then mine.moving, mine.since = false, vh.ticks()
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
  log(string.format("in the %s: %.1f, %.1f, %.1f, %d stars", there and room or where, at.x, at.y, at.z, stars()))
  if mine.day then D.arrived(where) end
end
G.left = function(why)                            -- the room let you go, and it was not us: to the hall
  if not c or not c.house then return end
  log("out of the " .. c.house.id .. ": " .. tostring(why))
  c.house, c.roomsShut = nil, true
  if why == "load" or why == "dead" or why == "moved" or c.moving or c.leaving or c.down then return end      -- the next look sees to these
  c.moving = true
  vh.after(0, function() if c and not c.leaving and not c.down then enter("station") end end)
end
-- The way out that moves you. How: what the log and the notice say; free: at the gate, else where you were.
local function leave(how, text, free)
  if not c or c.leaving then return end
  c.leaving, c.out = true, how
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
-- The intake: you are written down in the rooms of the station, then it goes on in its hall. Whatever comes between, the hall is there.
local INTAKE = {
  {"Name, date of birth, and everything out of your pockets. It goes into this bag, and you get all of it back.", {{id = "ok", text = "Here you are"}, {id = "law", text = "I want a lawyer"}}, law = "That is your right. The list hangs downstairs. Now your pockets, please."},
  {"Your fingers on the glass, one after the other. Slowly, else we do it again.", {{id = "ok", text = "Done"}, {id = "joke", text = "Do I get a discount?"}}, joke = "Very funny. The left hand as well."},
  {"Look straight ahead. And now to the side. That was all, downstairs they wait for you.", {{id = "ok", text = "Let's go"}}},
}
local function book(who)                          -- what the officer has written about you: the time, and what was in your pockets
  local out = {{"Sentence", clockText(who.total)}, {kind = "section", text = "Taken into the bag"}}
  for i, g in ipairs(who.guns or {}) do
    if i == 7 and #who.guns > 7 then out[#out + 1] = string.format("and %d more", #who.guns - 6) break end
    out[#out + 1] = {g[2], ""}
  end
  if #out == 2 then out[3] = "No weapons." end
  return out
end
local function intake()
  local mine = c
  if not cfg.intake or not mine.intake or R.failed or not rowsOn() then return end
  R.settled()                                     -- you sit for whatever it was
  remember()
  local function still() return c == mine and not mine.leaving and not mine.down end
  local x, why = R.open{name = "Intake officer", caption = "Police station, intake", still = still, moves = true, way = "prisoners", window = W}
  if not x then return log("the intake is left out: " .. tostring(why)) end
  mine.writes = true
  for _, s in ipairs(INTAKE) do
    if not still() or R.here() ~= x or x.closing then break end
    local text = s[1]
    if s == INTAKE[1] and #mine.guns > 0 then text, mine.listed = text .. " Weapons: " .. arms.words(mine.guns) .. ".", true end
    local paper = {title = "Intake", icon = "shield", look = "counter", says = s[1], facts = function() return book(mine) end}
    local id = R.ask(x, text, s[2], 25, paper)
    if id and s[id] and still() and R.here() == x then
      paper.says = nil
      R.ask(x, s[id], {{id = "ok", text = "All right"}}, 25, paper)
    end
  end
  mine.writes = nil
  while x.closing and R.here() == x do vh.wait(150) end      -- it was ended meanwhile: you stand where you came from, and are taken to the hall
  if still() and R.here() == x and R.close(x, {x = STATION.x, y = STATION.y, z = STATION.z - 1.0}) then mine.here = true end
end
local most = {n = 0, at = -1e9}                   -- how many stars there were in the last minutes
local function overdue() local q = A and A.my.due return q and q.late and q or nil end      -- a sentence of the court you did not begin
local function minutesNow()                       -- how long a sentence after an arrest is
  if overdue() then return overdue().minutes end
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
  local old = not try and not test and not o and overdue()      -- arrested with a sentence of the court open: it is that one you serve
  if old then o = {minutes = old.minutes, court = old.id} end
  local weapon = vh.weapon(ped)
  local total = (test and test.minutes or o and o.minutes or try and cfg.minutes or minutesNow()) * 60000
  local yard = cfg.yard
  if test then yard = test.yard end
  local here = from and flat(at, STATION) < 6 and math.abs(at.z - STATION.z) < 2      -- in the hall: no way there any more
  if not from then from = {x = at.x, y = at.y, z = at.z, h = n("ENTITY::GET_ENTITY_HEADING", ped)} end
  c = {try = try, ped = ped, model = modelOf(ped), home = from, here = here or nil,
       weapon = weapon and weapon ~= 0 and not UNARMED[weapon] and weapon or nil, total = total, left = total, yard = yard,
       stationTill = total - math.min(STATION_MOST, total // 3), place = "station", moving = true, prompts = {}, done = {}, calmed = {}, calms = 0, count = 0, last = vh.ticks(), tell = 0, court = o and o.court, intake = not test}
  c.guns = arms.look(ped)
  if held then c.rows, held = held.rows, nil; vh.store.delete("held") end      -- they were on for the question already
  c.killing = c.court and A.my.due and A.my.due.killing or nil
  if old then A.begun(total) end
  if cfg.day and not test then D.begin(c) end
  log(string.format("%s: %d minutes, from %.1f, %.1f, %.1f%s", try and "a try" or "a sentence", total // 60000, from.x, from.y, from.z, here and ", you are there already" or ""))
  vh.after(0, function()
    local mine = c
    if mine then intake() end
    if mine and c == mine and mine.here and mine.intake and cfg.holding and rowsOn() and not mine.leaving and not mine.down then
      C.run(mine, function() return c == mine and not mine.leaving and not mine.down and me() == mine.ped and not dead(mine.ped) end, math.min(45000, mine.total // 4), function() X.look(mine) end)
      mine.here = nil                             -- no longer in the hall: the next way begins in the dark
    end
    if mine and c == mine and not mine.leaving and not mine.down then
      vh.after(900, C.stop)                       -- once it is dark
      enter("station")
    end
  end)
  return true
end

-- ---------------------------------------------------------------------------------------------------- the day in there, and what comes after
local H = {n = n, room = function() return c and c.house end, places = PLACES, jobs = JOBS, cop = COP, unarmed = UNARMED, decide = decide, windows = W, why = whyNot, gate = GATE, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end})}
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
C = load(vh.read_file("holding.lua"), "=holding")()(vh, {n = n, S = S, log = log, put = put})
X = load(vh.read_file("struck.lua"), "=struck")()(vh, {n = n, S = S, log = log, say = say, cop = COP, id = ID, people = function() local d = D.now() return d and d.people or {} end, raise = function(why) if c and c.day then D.raise(3, why) end end})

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
    local ok, why = vh.cash_take(price, "Bail")
    log("bail out of the wallet, " .. price .. ": " .. tostring(why))
    if not ok then return say("bail was not paid: " .. tostring(why)) end
    vh.emit("expense", {from = ID, what = "bail", sum = price, t = S.minute()})
    return served("bail", "bail is paid, you are free")
  end
  local b = vh.bank()
  if not b then return say("the account can't be reached") end
  local ok, why = vh.bank_take(price, "Bail")
  log("bail out of the account, " .. price .. ": " .. tostring(why))
  if not ok then return say("bail was not paid: " .. tostring(why)) end
  vh.emit("expense", {from = ID, what = "bail", sum = price, t = S.minute()})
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
  if c.killing then return say("there is no bail for a killing") end
  if c.paying then return say("the bail is on its way") end
  if c.ask then W.close(c.ask) end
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
    window = {icon = "bank", look = "counter", facts = function()
      if c ~= mine then return {} end
      local out = {{"Left of your sentence", clockText(c.left)}}
      if not c.try then
        out[2] = {"For each minute", "$" .. BAIL[cfg.bail]}
        out[3], out[4] = {"In your wallet", "$" .. (vh.cash() or 0)}, vh.has("bank_take") and {"On your account", "$" .. (vh.bank() or 0)} or nil
      end
      return out
    end},
    on_answer = function(id)
      if c ~= mine then return end
      c.ask = nil
      if me() ~= c.ped then return end                                  -- the other one is played: nobody pays for somebody else
      if id == "wallet" or id == "bank" then pay(id, price) end       -- the price that was asked, also when a minute has passed
    end}
  if not c.ask then say("not now, try again in a moment") end
end

-- The plan of the day: when what begins, and how you stand there. Bail is one key further.
function H.plan()
  if not c or c.leaving then return say("there is no sentence") end
  if not c.day then return say("this sentence is too short for a day. " .. clockText(c.left) .. " left") end
  if c.down or c.moving then return say("not now, try again in a moment") end
  if c.ask then W.close(c.ask) end
  local mine, w = c, {icon = "note", says = false}
  w.sub, w.facts = "Good conduct takes time off", function() return c == mine and D.plan(w) or {} end
  c.ask = decide{title = "Day " .. D.dayNo(), text = D.words() .. ". Conduct " .. c.day.conduct .. ", respect " .. c.day.respect, options = {{id = "bail", text = "Pay bail", right = c.try and "$0" or "$" .. bailPrice()}}, confirm = "Choose", cancel = "Back to the day",
    window = w, on_answer = function(id)
      if c ~= mine then return end
      c.ask = nil
      if id == "bail" then vh.after(100, bail) end
    end}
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
  elseif c.house and not hurt and now - (c.shot or -99999) > 5000 then      -- the guards of the game do not want you in that room: the next one is there
    if c.house.real then c.blockShut = true else c.roomsShut = true end
    c.clear, c.moving = true, true
    vh.after(0, function() if c and not c.leaving and not c.down then enter("station") end end)
  else                                            -- you attacked somebody: the stars are yours. Else they are not
    c.clear = not hurt and now - (c.shot or -99999) > 5000 and (c.calms > 0 or now - (c.fought or -99999) > 5000)
    c.attacked = not c.clear
    leave(c.clear and "the officers came for no reason" or "you attacked somebody", c.clear and "something went wrong, you are back" or "you started a fight. That is not how you serve a sentence")
  end
  return true
end
local function line(now)
  local left, mid, warn = c.house and c.house.name or HEADS[c.place], "Walk to a symbol to shorten it", false
  if c.writes then left, mid = "Intake", "An officer writes you down"
  elseif C.text() then left, mid = "Police station", C.text()
  elseif c.down then left, mid = "Prison", "You will wake up in the infirmary"
  elseif c.place == "infirmary" then mid = c.bed and "You are looked after, " .. math.max(1, math.ceil((c.bed - now) / 1000)) .. " s" or nil end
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
  if c.leaving then return close(FREE[c.out] and c.out or "death on the way out", not FREE[c.out]) end      -- served or paid, and dead at the gate: that stays served
  local guard = byGuards(ped)
  hidePrompts()
  D.moved()
  if c.ask then W.close(c.ask); c.ask = nil end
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
  if now >= (c.hitAt or 0) then c.hitAt = now + 500 X.look(c) end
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
    local other = to == "station" and c.place == "station" and cfg.rooms and not c.roomsShut and not D.busy() and D.room() ~= (c.house and c.house.id)      -- from the cell to the canteen
    if (to ~= c.place or other) and not c.day.way then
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
local symbols = {at = -1e9}                       -- where the symbols of the day stand, looked up four times a second and not for every frame
vh.on_frame(function()
  if not c or c.moving or c.job or not canDraw then return end
  local list = JOBS[c.place]
  if c.day then
    local now = vh.ticks()
    if now - symbols.at >= 250 or symbols.of ~= c or symbols.place ~= c.place then symbols.at, symbols.of, symbols.place, symbols.list = now, c, c.place, c.place == "infirmary" and {} or D.points() end
    list = symbols.list
  end
  for _, job in ipairs(list) do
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
local waits                                       -- since when the question after an arrest waits for the game's camera
local before                                      -- place and money while the screen was still light
local function charges(fine)                      -- what there is to know before you choose
  local late = overdue()
  local out = {}
  if vh.ticks() - most.at <= 600000 and most.n > 0 then out[1] = {"Stars", tostring(most.n)} end
  if late then out[#out + 1] = {"The court's sentence", "overdue", tone = "bad"} end
  out[#out + 1] = {"Sentence", string.format("%d min", minutesNow())}
  if fine then out[#out + 1] = {"Or the fine", "$" .. fine} end
  out[#out + 1] = {"Stop at any time", "yes", tone = "good"}
  if cfg.day then out[#out + 1] = {"A whole day in there", "10 min"} end
  return out
end
local function ask()
  if question or not cfg.ask then return end
  if whyNot() then return log("not asked: " .. whyNot()) end
  question = decide{title = "Prison", text = "You were arrested. Do you want to serve a short sentence in Hamlet? You can stop at any time.",
    note = "It costs nothing. Only bail does, and you are asked first.",
    options = {{id = "go", text = "Serve the sentence", right = string.format("%d min", minutesNow())}, {id = "no", text = "Go free"}}, confirm = "Confirm", cancel = "Go free", seconds = 45, window = {sub = "After your arrest", icon = "shield", look = "counter", facts = charges()},
    on_answer = function(id, why)
      question = nil
      log("the answer: " .. tostring(id or why))
      if id == "go" and begin(false) then vh.emit("arrest_served", {from = "prison"}) end      -- Police Supremacy closes what the pursuit was about
    end}
end
-- Police Supremacy: you gave yourself up (event "prison_offer" {from, fine, home, how}). The same question with the fine as the other way
-- out; the answer is "prison_answer" {yes}. Every way but your yes means the fine, and it is given exactly once. home: where you gave up,
-- when a patrol car has brought you here meanwhile.
-- how: "given" or nothing, "held" (they had to take hold of you), "shot", or "arrest" (a warrant, a traffic stop).
local HOW = {
  given = {"You gave yourself up. Do you want to serve a short sentence in Hamlet instead of the fine? You can stop at any time.", "You gave yourself up"},
  held = {"The police held you down. Do you want to serve a short sentence in Hamlet instead of the fine? You can stop at any time.", "Held down by the police"},
  shot = {"The police shot you down. Do you want to serve a short sentence in Hamlet instead of the fine? You can stop at any time.", "Shot down by the police"},
  arrest = {"The police arrested you. Do you want to serve a short sentence in Hamlet instead of the fine? You can stop at any time.", "After your arrest"},
}
local offered = 0
local function offer(fine, home, how)
  local words = HOW[how] or HOW.given
  offered = offered + 1
  local mine = offered
  local function answer(yes, why)
    if mine ~= offered then return end           -- a load came between, or this part was switched off
    offered = offered + 1
    log("you gave yourself up: " .. (yes and "a sentence" or "the fine, " .. why))
    if not yes then vh.after(2500, function() if not question and mine == offered - 1 then hold(false) end end) end      -- City services takes you out of the hall first
    vh.emit("prison_answer", {yes = yes})
    if not yes and overdue() then vh.after(3000, function() if overdue() then A.still() end end) end      -- a fine does not settle what a court decided
  end
  if not cfg.ask then return answer(false, "not asked") end
  local ped = me()
  if ped and home and flat(posOf(ped), STATION) < 25 then hold(true) end
  vh.after(1200, function()                       -- the stars need a moment to go
    if mine ~= offered then return end
    local why = question and "another question is open" or whyNot()
    if why then return answer(false, why) end
    question = decide{title = "Prison", text = words[1],
      note = "The sentence costs nothing. Stop it early, and the rest of the fine is asked for after all. Bail costs money, and you are asked first.",
      options = {{id = "fine", text = "Pay the fine", right = "$" .. fine}, {id = "go", text = "Serve the sentence", right = string.format("%d min", minutesNow())}}, confirm = "Confirm", cancel = "Pay the fine", seconds = 45, window = {sub = words[2], icon = "shield", look = "counter", facts = charges(fine)},
      on_answer = function(id, why)
        question = nil
        if id ~= "go" then return answer(false, "your answer: " .. tostring(id or why)) end
        local function go()
          if mine ~= offered then return end     -- a load or the switch meanwhile
          if begin(false, nil, home) and c and not c.court then c.fine = fine end      -- it stands for this fine; a sentence of the court is its own matter
          answer(c ~= nil, "it could not begin")
        end
        if A.sceneState ~= "station" then return go() end
        -- You stand there in cuffs: an officer of City services fetches you first, and says "fetched" when it is dark and they are off
        vh.emit("own_arrest_fetch", {from = "prison"})
        vh.after(0, function()
          local till = vh.ticks() + 12000
          while mine == offered and A.sceneState == "station" and vh.ticks() < till do vh.wait(100) end
          go()
        end)
      end}
    if not question then answer(false, "the question could not be shown") end
  end)
end
vh.on("prison_offer", function(_, v)
  if type(v) ~= "table" then return end
  local h = type(v.home) == "table" and v.home or {}
  local x, y, z = tonumber(h.x), tonumber(h.y), tonumber(h.z)
  offer(math.max(0, math.floor(tonumber(v.fine) or 0)), x and y and z and {x = x, y = y, z = z, h = tonumber(h.h)} or nil, v.how)
end)
local function noOffer()                          -- a load or the switch: that question is over, unanswered
  waits = nil
  offered = offered + 1
  hold(false)
  if question then W.close(question); question = nil end
end
-- City services takes you to the station as a scene (event "own_arrest_state"): its cuffs are none of the game's. It says so every three
-- seconds. Only when the game's own arrest comes in between, the watch looks again at once.
local sceneTill = -99999
vh.on("own_arrest_state", function(_, v)
  if type(v) ~= "table" then return end
  A.sceneState = v.state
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
  local level = stars(ped)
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
  -- After it sets you free the game keeps a camera of its own on you until you move, however long that takes (seen 2026-12-28: more
  -- than a minute). No window comes up over that, and a panel would be gone after a minute without having been seen.
  if waits then
    if arrest then waits = nil
    elseif whyNot() then log("not asked: " .. whyNot()) waits = nil
    elseif n("CAM::IS_GAMEPLAY_CAM_RENDERING") ~= false and not black then
      if now - waits > 1000 then log(string.format("the camera is yours again after %.0f s", (now - waits) / 1000)) end
      waits = nil
      ask()
    elseif now - waits > 600000 then log("not asked: the game kept its camera for ten minutes") waits = nil end
  end
  local a = arrest
  if not a then return end
  a.black = a.black or black
  if black or was[1] or was[2] or was[3] or was[4] or stars(ped) > 0 then a.calm = now end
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
    if sure and not a.inside then starsAt, waits = -99999, now end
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
  arrest, starsAt, waits = nil, -99999, nil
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
    return W.close(p.id)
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
local function atOnce(why)                        -- nothing may wait here: home at once
  noOffer()
  local other = why == "load" or why == "undo" or why == "fresh"      -- another save: you stay where it has you
  if other then R.drop("the game was loaded") else R.stop() end
  local mine = c
  if not mine then return end
  if other then return close("a load", true) end
  local ped = me()
  if ped and ped == mine.ped and not dead(ped) and not (mine.down and dark()) then put(ped, mine.home, mine.home.h) end
  close("switched off")
end
vh.on_stop(function(why) atOnce(why); A.hide() end)

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("Prison")
page:info("In testing, a first stage: an arrest can lead to a short sentence in Hamlet, if you say yes.")
page:help("A sentence is a day in there: roll call, breakfast, work, yard, dinner and lock-up, ten real minutes from morning to evening by the prison's own clock. You sleep and eat in the cell block of the game. With Shops and counters on you work in a workshop. If a room does not come, the hall of the police station stands in for it.")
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
page:action("The plan of the day", H.plan)
page:status("Conduct and respect", function() return c and c.day and c.day.conduct .. " and " .. c.day.respect .. " of 100" or "-" end)
page:status("Earned in there", function() return c and c.day and "$" .. c.day.wage .. ", " .. c.day.offs // 1000 .. " s less" or "-" end)
page:status("The alarm", function() return c and c.day and ({[0] = "quiet", "a warning", "a search", "everybody in"})[c.day.alarm] or "-" end)
page:help("Good conduct takes time off with every part of the day, a third of the sentence at most. Respect decides how much somebody dares.")
page:section("Afterwards")
page:status("On probation", function() local p = A.my.prob; return p and string.format("%d days left, %d of 2 reports, %d breaches", math.max(0, p.till - S.day()), p.reports, p.breaches) or "none" end)
page:action("Way to the nearest police station", function() local p = me(); if p then A.guide(posOf(p)) end end)
page:action("End the probation now", function() if A.my.prob then A.endProbation("probation is over, because you wanted it") else say("there is no probation") end end)
page:status("Sentence of the court", function() local q = A.my.due; return q and q.minutes .. " min, " .. (q.late and "overdue, there is a warrant" or q.till - S.day() > 1 and q.till - S.day() .. " days left to begin it" or "until tomorrow evening") or "none" end)
page:action("Begin the sentence of the court", function() A.serve() end)
page:help("The part Record and court can send you here. Begin it within a day of the game, else there is a warrant.")
page:action("Day release: only the evenings", function() A.aid.release() end)
page:help("In testing. Up to 15 minutes: you work by day and sign in at a police station between 19 and 23 h, one evening for each five minutes. A good day at work takes one off.")
page:action("Bail office: three more days", function() A.aid.bond() end)
page:help("In testing. $100 for each minute of the sentence, once for each. You begin it later.")
page:status("Day release", function() local q = A.my.release; return q and A.aid.left(q) .. " evenings left, missed " .. q.missed or "no" end)
page:status("Your officer", function() local p = A.my.prob; return A.aid.name() .. (p and ", trust " .. (p.trust or 50) .. " of 100" or "") end)
page:action("Fetch the parcel", function() A.aid.parcel() end)
page:help("In testing. After a sentence of the court or ten minutes and more: $40, something to eat and a bandage. With it come three firms that ask no questions and a room that counts as your home for the evening check.")
cfg = page:settings({
  {id = "ask", label = "Ask after an arrest", section = "Settings", default = true, help = "A question, never by itself, also when you give yourself up to Police Supremacy. Off: only Try it."},
  {id = "holding", label = "A cell in the station first", default = true, help = "After the intake an officer walks you into one of the cells of the station of Hamlet, and you sit there until the van leaves. The time counts. Needs the intake."},
  {id = "intake", label = "Intake inside the station", default = true, help = "In testing. A sentence begins in the real rooms of the police station of Hamlet: an officer writes you down, then you go to the hall. Does the game not let you in, it begins in the hall as before."},
  {id = "minutes", label = "Sentence", min = 1, max = 10, step = 1, default = 3, unit = "min", help = "Minutes of play. The clock and the save are not touched. Meanwhile Never wanted and Police ignore you (Wanted) are on, and as they were afterwards."},
  {id = "length", label = "Length after an arrest", options = {"As set above", "By the stars"}, default = 1, help = "By the stars: one or two are 4 minutes, three are 10, more are 20."},
  {id = "day", label = "A day with roll call, work and yard", default = true, help = "Off: the short course of before, station and yard with things to do."},
  {id = "rooms", label = "Cell, canteen and workshop", default = true, help = "In testing. The cell and the day room are the game's own cell block at Hamlet. The workshop needs Shops and counters with its rooms; without it you work in the hall of the police station."},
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
page:key("plan", "The plan of the day", nil, H.plan)
