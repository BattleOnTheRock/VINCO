-- Street race: record your own tracks by driving them, then race them against the clock. Checkpoints are glowing 3D
-- arrows on the road (vh.draw_arrow3d) and a marker on the map; the best time and the split at each checkpoint are kept
-- per track. A track that ends near its start can be driven in laps. Since 2026-12-21 up to five rivals can race you on
-- your own tracks (off until you choose them): cars like yours or a random mix, driven by the game's own drivers from
-- checkpoint to checkpoint, members of the Crew mod among them. They never catch up by magic: no speed is added when
-- they fall behind. Rivals are spawned (SETTINGS > Labs > experimental spawning). Built-in mod. VINCO (PolyForm Noncommercial 1.0.0). In testing.
-- Since 0.4.0 the mod makes tracks by itself: from the road you stand on it feels its way along the road nodes
-- (vh.road_near), 110 m at a time, round in a loop or from A to B. Prizes, paid by the game's own pay-in (vh.cash_add):
-- $1,000 inside the time limit, $1,500 for each rival when you come first, $250 for each of two small tasks: $9,000 at most.
-- Since 0.5.0 modes.lua beside this file adds kinds of race, stakes, the league of the eight, tracks as text and nights with police.
-- Since 0.7.0 the grid is looked at before anybody is put there (free.lua), and a mission, an arrest or a load call the race off: the stake
-- comes back. The eight have tempers, ask for a rematch, and Beto brings people together.
-- Fair opponents (fair.lua, on unless switched off): who comes, how fast they are and where they make a mistake is settled before the start
-- and never looks at you. Prizes and stakes go by "How good". Switched off, all of it is as it was.

local tracks = vh.store.get("tracks", {})   -- {name, cps = {{x, y, z, h}, ...}, best = ms or nil, splits = {ms, ...}, more = {l3 = {best, splits}}}: more laps
local cfg = vh.store.get("cfg", {laps = 1, size = 2})
cfg.rivals, cfg.skill, cfg.cars, cfg.crew = cfg.rivals or 0, cfg.skill or 2, cfg.cars or 1, cfg.crew ~= false
cfg.length, cfg.shape, cfg.limit = cfg.length or 2, cfg.shape or 1, cfg.limit or 2
cfg.prizes, cfg.tasks = cfg.prizes ~= false, cfg.tasks ~= false
cfg.fair = cfg.fair ~= false
local LENGTHS = {2000, 4000, 7000}
local LIMITS = {{"Easy", 14}, {"Normal", 18}, {"Hard", 23}}   -- the average speed it takes, m/s
local PRIZE_TIME, PRIZE_RIVAL, PRIZE_TASK, PRIZE_LENGTH = 1000, 1500, 250, 1500   -- dollars; metres a race needs to pay
local made, making = nil, false      -- the last track the mod made; is one being made
local stats = vh.store.get("stats", {races = 0, wins = 0, earned = 0})
local owed = vh.store.get("owed", 0) -- prize money the wallet had no room for yet
local SKILLS = {{"Relaxed", 24, 0.5, 0.2}, {"Fast", 34, 0.8, 0.5}, {"Professional", 46, 1.0, 0.8}}   -- m/s, ability, aggression
local DRIVERS = {"a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_hiphop_casual_mixed_mid_00",
                 "a_f_y_aa_nightlife_casual_mixed_mid_00", "a_m_y_aa_motocrosscity_casual_mixed_mid_00"}
local CARS = {"banshee", "buffalo6", "sultan", "elegy", "dominator7", "cometretro", "gauntlet4", "comet7"}
local NAMES = {"Vega", "Duke", "Lola", "Santos", "Birdie", "Knox", "Rosa", "Flint"}
local RACE_STYLE, CALM_STYLE = 1074528293, 786603       -- the menu's Auto-drive "rushed" style: overtakes, runs red lights
local crewList = {}
local SIZES = {0.8, 1.2, 1.7}
local MAX_TRACKS, MAX_CPS = 20, 100
local GAP, BEND = 120, 35          -- a checkpoint every 120 m, or after a bend of 35 degrees once 40 m on
local REACH = 14                    -- metres to pass a checkpoint
local rec, race = nil, nil         -- recording: {cps, last, lastH}; race: {t, state, i, lap, start, splits, mark}
local pick = 1
local M                             -- modes.lua: loaded further down; nil when the menu gives this mod no files
local X = vh.read_file and vh.read_file("fair.lua") and load(vh.read_file("fair.lua"), "=fair")()(math.random) or nil      -- nil: as with the row switched off

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function car() local p = me(); return p and n("PED::GET_VEHICLE_PED_IS_USING", p, false) end
local function dist(a, b) local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z; return math.sqrt(dx * dx + dy * dy + dz * dz) end
local function headingTo(a, b) return math.deg(math.atan(-(b.x - a.x), b.y - a.y)) % 360 end
local function angleDiff(a, b) local d = (a - b + 540) % 360 - 180; return math.abs(d) end
local function save() vh.store.set("tracks", tracks) end
local function timeText(ms)
  if not ms then return "-" end
  return string.format("%d:%05.2f", ms // 60000, (ms % 60000) / 1000)
end
local function ground(v)
  local p = n("ENTITY::GET_ENTITY_COORDS", v, true)
  local h = n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", v, true)
  return {x = p.x, y = p.y, z = p.z - math.max(0, math.min(h or 0.5, 2.0)), h = math.deg(n("ENTITY::GET_ENTITY_HEADING", v))}      -- radians in the game, degrees here
end
local function closedLoop(t) return #t.cps >= 4 and dist(t.cps[1], t.cps[#t.cps]) < 60 end
-- The best time of a track, one for each number of laps (three laps can't beat one). One lap: in the track itself.
local function lapsOf(t) return closedLoop(t) and cfg.laps or 1 end
local function record(t, laps, make)
  if laps == 1 then return t end
  if make then t.more = t.more or {}; t.more["l" .. laps] = t.more["l" .. laps] or {} end
  return t.more and t.more["l" .. laps] or {}
end
for _, t in ipairs(tracks) do                     -- up to 2026-12-22 there was one for all: its splits tell the laps
  local laps = t.splits and #t.cps > 0 and #t.splits // #t.cps or 1
  if t.best and laps > 1 then
    local r = record(t, laps, true)
    r.best, r.splits, t.best, t.splits = t.best, t.splits, nil, nil
  end
end
local names = {}
local page
local function pos3(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function rebuild() end   -- set below

-- ---------------------------------------------------------------------------------------------------- recording
local function startRecording()
  local v = car()
  if not v then return vh.notify("Street race: get into a vehicle first") end
  if race then return vh.notify("Street race: finish or give up the race first") end
  if #tracks >= MAX_TRACKS then return vh.notify("Street race: 20 tracks is the limit - delete one first") end
  local g = ground(v)
  rec = {cps = {g}, last = g, lastH = g.h}
  vh.emit("race_recording", {})
  vh.notify("Street race: recording - drive the track, then 'Finish the track here'")
end
local function finishRecording()
  if not rec then return vh.notify("Street race: not recording") end
  local v = car()
  if v then
    local g = ground(v)
    if dist(g, rec.last) > 15 then table.insert(rec.cps, g) end
  end
  if #rec.cps < 3 then rec = nil; return vh.notify("Street race: a track needs at least 3 checkpoints - drive further") end
  for i = 1, #rec.cps - 1 do rec.cps[i].h = headingTo(rec.cps[i], rec.cps[i + 1]) end
  local t = {name = "Track " .. (#tracks + 1), cps = rec.cps}
  table.insert(tracks, t)
  rec = nil
  save()
  pick = #tracks
  rebuild()
  vh.notify(string.format("Street race: %s saved, %d checkpoints%s", t.name, #t.cps, closedLoop(t) and " (a loop: laps work)" or ""))
end

-- ---------------------------------------------------------------------------------------------------- tracks made by the mod
local function along(p, h, d) return {x = p.x - math.sin(math.rad(h)) * d, y = p.y + math.cos(math.rad(h)) * d, z = p.z} end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function trackLength(t)
  local d = 0
  for i = 2, #t.cps do d = d + dist(t.cps[i - 1], t.cps[i]) end
  return d
end
local TURNS = {0, 20, -20, 45, -45, 90, -90}
-- the next point of the road from p, travelling towards d, best towards the heading aim; used: points not to come near again
local function nextPoint(p, d, aim, used)
  local best, bestScore
  for _, turn in ipairs(TURNS) do
    local probe = along(p, d + turn, 110)
    local s, h = vh.road_near(probe)
    local gap = s and flat(s, p)
    if s and gap > 55 and gap < 190 and flat(s, probe) < 45 and math.abs(s.z - p.z) < 18 then
      local way = headingTo(p, s)
      local ok = angleDiff(way, d) < 115
      for _, u in ipairs(used) do if flat(u, s) < 45 then ok = false; break end end
      if ok then
        -- is there road half way too? else the two points lie on different roads, with houses or water between them
        local middle = {x = (p.x + s.x) / 2, y = (p.y + s.y) / 2, z = (p.z + s.z) / 2}
        local m = vh.road_near(middle)
        local off = m and flat(m, middle) or 99
        if off < 45 then
          local axis = math.min(angleDiff(h, way), angleDiff(h + 180, way))
          local score = angleDiff(way, aim) + axis * 0.5 + off * 0.8 + angleDiff(way, d) * 0.3
          if not best or score < bestScore then best, bestScore = {x = s.x, y = s.y, z = s.z}, score end
        end
      end
    end
  end
  return best
end
-- runs in a coroutine, one point a frame. Gives a track or nil and why not
local function trackFrom(from, spot, heading, metres, loop)
  local first, h = vh.road_near(spot)
  if not first or flat(first, from) > 150 then return nil, "no road near you" end
  if angleDiff(h, heading) > 90 then h = (h + 180) % 360 end
  local start = {x = first.x, y = first.y, z = first.z}
  local cps, ways, used, gone = {start}, {h}, {}, 0
  local side = math.random(2) == 1 and 90 or -90
  local radius = metres / (2 * math.pi)
  local centre = along(start, h + side, radius)
  local aim, backs = h, 0
  while #cps < MAX_CPS - 1 do
    local p = cps[#cps]
    if loop then
      if gone > metres * 0.6 and flat(p, start) < 170 then break end
      if gone > metres * 1.7 then break end
      local target = start
      if gone < metres * 0.72 then target = along(centre, h - side + (side > 0 and 1 or -1) * math.deg((gone + 220) / radius), radius) end
      aim = headingTo(p, target)
    else
      if gone >= metres then break end
      if #cps % 6 == 0 then aim = h + math.random(-60, 60) end
    end
    local s = nextPoint(p, ways[#ways], aim, used)
    if s then
      gone = gone + dist(p, s)
      if #cps > 1 then used[#used + 1] = p end     -- the start itself is wanted again at the end of a loop
      cps[#cps + 1], ways[#ways + 1] = s, headingTo(p, s)
    else                                -- a dead end: one step back, another way
      backs = backs + 1
      if #cps < 2 or backs > 15 then break end
      used[#used + 1] = p
      cps[#cps], ways[#ways] = nil, nil
      gone = gone - dist(p, cps[#cps])
      for i = #used, 1, -1 do if used[i] == cps[#cps] then table.remove(used, i) end end
    end
    vh.wait(10)
  end
  local closed = loop and #cps >= 5 and flat(cps[#cps], start) < 170
  if closed then
    if flat(cps[#cps], start) < 50 then cps[#cps] = nil end
    cps[#cps + 1] = {x = start.x, y = start.y, z = start.z}
  end
  for i = 1, #cps - 1 do cps[i].h = headingTo(cps[i], cps[i + 1]) end
  cps[#cps].h = closed and cps[1].h or #cps > 1 and cps[#cps - 1].h or h
  local t = {name = "New track", cps = cps}
  vh.log(string.format("street race: made %d checkpoints, %d m, %s, %d dead ends", #cps, trackLength(t) // 1, closed and "a loop" or "A to B", backs))
  if #cps < 5 or trackLength(t) < 700 then return nil, "the roads here are too short" end
  return t
end
-- The way you look first. On 2026-12-25 the road did not go on that way and the search was over after one point, beside a big road:
-- so the other way comes next, and then the roads around you.
local STARTS = {{0, 12}, {180, 12}, {90, 80}, {-90, 80}, {0, 100}, {180, 100}}
local function buildTrack(from, heading, metres, loop)
  local why
  for _, s in ipairs(STARTS) do
    local t, no = trackFrom(from, along(from, heading + s[1], s[2]), heading + s[1], metres, loop)
    if t then return t end
    why = why or no
  end
  return nil, why
end

-- ---------------------------------------------------------------------------------------------------- small tasks and prizes
local function speedText(ms)
  if vh.units() == "imperial" then return string.format("%d mph", math.floor(ms * 2.23694 + 0.5)) end
  return string.format("%d kph", math.floor(ms * 3.6 + 0.5))
end
-- each gets its state k and the sample s {speed, before, slip, seconds, place, progress}; k.done / k.failed; show = how far you are
local TASKS = {
  {text = function() return "Reach " .. speedText(36) end, step = function(k, s) if s.speed >= 36 then k.done = true end end},
  {text = function() return "10 s above " .. speedText(22) end, step = function(k, s)
    k.n = s.speed > 22 and (k.n or 0) + s.seconds or 0
    if k.n >= 10 then k.done = true end
  end, show = function(k) return string.format("%d/10", math.floor(k.n or 0)) end},
  {text = function() return "Drift for 3 s in all" end, step = function(k, s)
    if s.slip > 18 and s.slip < 100 and s.speed > 8 then k.n = (k.n or 0) + s.seconds end
    if (k.n or 0) >= 3 then k.done = true end
  end, show = function(k) return string.format("%.1f/3", k.n or 0) end},
  {text = function() return "No crash" end, atEnd = true, step = function(k, s) if s.before - s.speed > 7 then k.failed = true end end},
  {text = function() return "Lead at half way" end, rivals = true, step = function(k, s)
    if s.progress >= 0.5 then if s.place == 1 then k.done = true else k.failed = true end end
  end},
}
local function drawTasks(field)
  local pool, out = {}, {}
  for _, d in ipairs(TASKS) do if not d.rivals or field > 0 then pool[#pool + 1] = d end end
  for i = 1, 2 do out[i] = {def = table.remove(pool, math.random(#pool))} end
  return out
end
local function taskText(k)
  local mark = k.done and " (done)" or k.failed and " (missed)" or k.def.show and " " .. k.def.show(k) or ""
  return k.def.text() .. mark
end
local function sample(v, g, now)              -- four times a second
  local last = race.sample
  if last and now - last.at < 250 then return end
  local speed = n("ENTITY::GET_ENTITY_SPEED", v)
  race.sample = {at = now, g = g, speed = speed}
  if not last then return end
  local s = {speed = speed, before = last.speed, seconds = math.min(1, (now - last.at) / 1000), slip = 0, place = race.place or 1,
             progress = ((race.lap - 1) * #race.t.cps + race.i) / (race.laps * #race.t.cps)}
  if flat(last.g, g) > 1 then                 -- the way the car moves against the way it points
    local way = headingTo(last.g, g)
    s.slip = math.min(angleDiff(way, g.h), angleDiff(way, last.g.h))
  end
  for _, k in ipairs(race.tasks or {}) do if not k.done and not k.failed then k.def.step(k, s) end end
  if M then M.sample(race, s) end
end
local paying = false
local own = vh.store.get("own", 0)            -- how much of it is a stake of yours coming back: no income
local function payOut()                        -- $5,000 at a time, as the game's pay-in takes it; the wallet holds $20,000
  if paying or owed < 1 then return end
  paying = true
  vh.after(0, function()
    local paid = 0
    local fine, err = pcall(function()
    while owed > 0 do
      local part = math.min(5000, owed)
      local ok, why = vh.cash_add(part)
      if not ok then
        vh.notify(string.format("Street race: $%d of your prize is kept for you - %s (row 'Collect prize money')", owed, tostring(why)))
        break
      end
      owed, paid = owed - part, paid + part
      vh.store.set("owed", owed)
      local back = math.min(own, part)
      if back > 0 then own = own - back; vh.store.set("own", own); vh.emit("untaxed", {from = "street-race", amount = back, what = "a stake", t = M and M.minute() or nil}) end
      stats.earned = stats.earned + part - back
      vh.store.set("stats", stats)
      if part > back then vh.emit("income", {from = "street-race", what = "won at a street race", sum = part - back, kind = "prize", t = M and M.minute() or nil}) end
      if owed > 0 then vh.wait(2500) end
    end
    end)
    if paid > 0 then vh.log("street race: paid $" .. paid) end
    paying = false                              -- also after an error: 'Collect prize money' has to work again
    if not fine then error(err, 0) end
  end)
end
local function prizes(elapsed, place)          -- what the finished race is worth, and the words for it
  local sum, words = 0, {}
  local function add(amount, text) if amount > 0 then sum = sum + amount; words[#words + 1] = text .. " $" .. amount end end
  stats.races = stats.races + 1
  if race.field > 0 and place == 1 then stats.wins = stats.wins + 1 end
  vh.store.set("stats", stats)
  if not race.pays then return 0, "" end
  local share = race.fair and M and M.share() or 1      -- a prize race beyond the two of the day
  local function part(amount, worth) return math.floor(amount * (race.fair and worth or 1) * share) end
  if elapsed <= race.limit then add(part(PRIZE_TIME, X and X.worth(race.limitOf)), "time") end
  if place == 1 then add(part(PRIZE_RIVAL * race.field, X and X.worth(race.skill)), "first place") end
  for _, k in ipairs(race.tasks) do
    if k.def.atEnd and not k.failed then k.done = true end
    if k.done then add(part(PRIZE_TASK, 1), k.def.text():lower()) end
  end
  if sum > 0 then
    owed = owed + sum; vh.store.set("owed", owed); payOut()
    if M then M.won() end
  end
  return sum, table.concat(words, ", ")
end

-- What is said at the end: whole sentences with places for names and numbers, so that each language has its own order of the words.
-- By whether there were rivals and whether it was the best time; in each: without prizes, no prize this time, a prize.
local RESULT = {
  alone_best = {"Street race: %s in %s. New best time!", "Street race: %s in %s. New best time! No prize this time.",
                "Street race: %s in %s. New best time! You win $%d (%s)."},
  alone = {"Street race: %s in %s. Your best time: %s.", "Street race: %s in %s. Your best time: %s. No prize this time.",
           "Street race: %s in %s. Your best time: %s. You win $%d (%s)."},
  rivals_best = {"Street race: %s in %s, place %d of %d. New best time!", "Street race: %s in %s, place %d of %d. New best time! No prize this time.",
                 "Street race: %s in %s, place %d of %d. New best time! You win $%d (%s)."},
  rivals = {"Street race: %s in %s, place %d of %d. Your best time: %s.", "Street race: %s in %s, place %d of %d. Your best time: %s. No prize this time.",
            "Street race: %s in %s, place %d of %d. Your best time: %s. You win $%d (%s)."},
}
-- place, field: nil without rivals. best: nil when this was the best time. sum, words: the prize
local function resultText(track, elapsed, place, field, best, pays, sum, words)
  local v = {track, timeText(elapsed)}
  if field then v[#v + 1], v[#v + 2] = place, field end
  if best then v[#v + 1] = timeText(best) end
  if sum > 0 then v[#v + 1], v[#v + 2] = sum, words end
  return string.format(RESULT[(field and "rivals" or "alone") .. (best and "" or "_best")][sum > 0 and 3 or pays and 2 or 1], table.unpack(v))
end

-- ---------------------------------------------------------------------------------------------------- the rivals
local leaving = {}            -- rivals on their way home after a race
local function gone(r, away)  -- away: the race is over, they drive off; else taken away
  if r.mark then vh.marker_remove(r.mark) end
  if away and n("ENTITY::DOES_ENTITY_EXIST", r.ped) and n("ENTITY::DOES_ENTITY_EXIST", r.car) then
    n("TASK::TASK_VEHICLE_DRIVE_WANDER", r.ped, r.car, 14.0, CALM_STYLE, false)
    leaving[r] = true
    vh.after(45000, function() leaving[r] = nil; vh.delete(r.ped); vh.delete(r.car) end)
  else vh.delete(r.ped); vh.delete(r.car) end
end
local function clearRivals(away)
  if not race or not race.rivals then return end
  for _, r in ipairs(race.rivals) do gone(r, away) end
  if race.crew then vh.emit("crew_race", {on = false}) end
  race.rivals = nil
end
local function rebuild_() rebuild() end      -- the one set further down
-- Who comes, in what car and how good they are today: settled once, while you are still on your way to the start. Nobody knows yet how
-- many of them find room there.
local function drawField(race_)
  if race_.drawn then return race_.drawn end
  local list = {}
  local names = race_.only and {table.unpack(race_.only)} or {table.unpack(NAMES)}
  local crew = cfg.crew and not race_.season and not race_.only and crewList or {}
  race_.crewed = #crew > 0
  for i = 1, race_.want do
    local who = crew[i]
    local d = {who = who, name = who and who.name or table.remove(names, race_.only and 1 or math.random(#names))}
    if M and not who then d.pace, d.hard, d.model = M.profile(d.name, race_.fair) end      -- the eight have a car and a way of their own
    d.pace, d.mix = d.pace or 0.94 + math.random() * 0.12, vh.find_model(CARS[math.random(#CARS)])
    if race_.fair then
      d.plan = X.plan{skill = race_.skill, speed = SKILLS[race_.skill][2], pace = d.pace, hard = d.hard, arrows = race_.laps * (#race_.t.cps - 1), metres = race_.metres}
    end
    list[i] = d
  end
  race_.drawn = list
  if race_.fair and #list > 0 then rebuild_() end      -- the page names them
  return list
end
local function placeRivals(race_)   -- in pairs behind the start line, facing the first checkpoint; from a timer. -> false: no room for anybody
  local t, v = race.t, car()
  if not v then return true end
  local a, b = t.cps[1], t.cps[2]
  local h = headingTo(a, b)
  local fx, fy = -math.sin(math.rad(h)), math.cos(math.rad(h))
  local mine = pos3(v)      -- you may stand short of the line: the grid begins behind your car, not in it
  local short = math.max(0, (a.x - mine.x) * fx + (a.y - mine.y) * fy)
  local spots = {}          -- the free ones, up to three rows further back when something stands on the grid
  for i = 1, race.want + (M and 6 or 0) do
    local back, side = short + 7 + math.floor((i - 1) / 2) * 8, (i % 2 == 1) and 2.2 or -2.2
    local at = {x = a.x - fx * back + fy * side, y = a.y - fy * back - fx * side, z = a.z + 0.6}
    if #spots < race.want and (not M or M.free(at)) then spots[#spots + 1] = at end
  end
  if #spots == 0 then return false end
  if #spots < race.want then vh.notify(string.format("Street race: there is room for %d of %d others at the start", #spots, race.want)) end
  race.rivals = {}
  local field = drawField(race_)
  if race_.crewed then race.crew = true; vh.emit("crew_race", {on = true}) end
  vh.emit("event_running", {id = "street-race"})      -- the others line up: nobody begins a scene beside them
  for i, at in ipairs(spots) do
    if i > 1 then vh.wait(50) end
    if race ~= race_ then return true end        -- given up meanwhile: those who stand here have been sent away
    local d = field[i]
    local who, hard = d.who, d.hard
    local model = cfg.cars == 1 and not race.season and vh.model_key(v) or d.model or d.mix or vh.model_key(v)
    local rc = vh.spawn_vehicle(model, at, math.rad(h))
    local driver = rc and vh.spawn_ped(who and math.tointeger(tonumber(who.model)) or vh.find_model(DRIVERS[(i - 1) % #DRIVERS + 1]), at, math.rad(h))
    if race ~= race_ then
      if rc then vh.delete(rc) end
      if driver then vh.delete(driver) end
      return true
    end
    if not driver then
      if rc then vh.delete(rc) end
      vh.notify("Street race: a rival could not be placed - is SETTINGS > Labs > experimental spawning ON?")
      break
    end
    for _, e in ipairs({rc, driver}) do n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true) end
    n("PED::SET_PED_INTO_VEHICLE", driver, rc, -1)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", driver, true)
    local s = SKILLS[race_.skill]
    n("PED::SET_DRIVER_ABILITY", driver, s[3])
    n("PED::SET_DRIVER_AGGRESSIVENESS", driver, math.max(0.0, math.min(1.0, s[4] + (hard or 0))))
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", rc, true, true, false)
    local r = {ped = driver, car = rc, i = 2, lap = 1, name = d.name, pace = d.pace, plan = d.plan}
    if r.plan then X.car(r.plan, tonumber((n("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", rc)))) end      -- the last thing that was open: their car
    r.mark = vh.marker_add_for(rc, "objective")
    if r.mark then vh.marker_name(r.mark, r.name); vh.marker_colour(r.mark, "orange") end
    race.rivals[#race.rivals + 1] = r
  end
  for i = #field, #race.rivals + 1, -1 do field[i] = nil end      -- those without room stay away
  if race_.fair and #race.rivals > 0 then
    local said = {}
    for _, r in ipairs(race.rivals) do said[#said + 1] = r.name .. " " .. r.plan.strength end
    vh.log(string.format("street race: fair opponents, difficulty %d, strength of 100: %s", race_.skill, table.concat(said, ", ")))
    vh.notify("Street race: against you, strength of 100: " .. table.concat(said, ", "))
    rebuild_()
  end
  return true
end
local function speedOf(r) return r.plan and r.plan.speed * (r.share or 1) or SKILLS[cfg.skill][2] * r.pace end
local function drive(r)   -- to the checkpoint after the next one where there is one: no braking at each arrow
  local t = race.t
  local c = t.cps[r.i]
  n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", r.ped, r.car, {x = c.x, y = c.y, z = c.z}, speedOf(r), 0, 0, RACE_STYLE, 6.0, 0.0)
  r.at = vh.ticks()
end
local function left(i, lap, p)  -- how far a driver still has to go, roughly: checkpoints, then metres
  local t = race.t
  return (race.laps - lap) * #t.cps * 1000 + (#t.cps - i) * 1000 + math.min(999, dist(p, t.cps[math.min(i, #t.cps)]))
end
-- Fair opponents: the start, the mistakes of their plan, and what becomes of somebody who is stuck. True: they stand on purpose.
local function fairStep(r, now, p)
  local t, plan = race.t, r.plan
  if r.goAt then
    if now < r.goAt then return true end
    r.goAt = nil
    drive(r)
  end
  if r.slowTill and now >= r.slowTill then
    r.slowTill, r.share = nil, nil
    n("TASK::SET_DRIVE_TASK_CRUISE_SPEED", r.ped, speedOf(r))
  end
  r.still = r.still or {passed = now}
  local from, to = t.cps[r.i - 1], t.cps[r.i]
  local what = X.stuck(r.still, now, p, function() return M ~= nil and M.hidden(p) and M.hidden(from) and M.free(from) end)
  if what == "again" then drive(r)
  elseif what == "back" then                      -- to the last arrow they passed, never further on, and they stand there for a moment
    local h = math.rad(headingTo(from, to))
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", r.car, {x = from.x, y = from.y, z = from.z + 0.6}, false, false, false, 0.0)
    n("ENTITY::SET_ENTITY_HEADING", r.car, h)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", r.car, true, 0, false)
    r.goAt = now + X.HOLD
    vh.log("street race: " .. r.name .. " was stuck and stands at the last arrow again")
  elseif what == "out" then
    r.out = true
    if r.mark then vh.marker_remove(r.mark); r.mark = nil end
    vh.notify("Street race: " .. r.name .. " gives up")
  end
end
local function fairPassed(r, now)                 -- through an arrow: is it one of those where they make a mistake?
  r.still = r.still or {}
  r.still.passed = now
  local slip = r.plan.slips[(r.lap - 1) * (#race.t.cps - 1) + r.i - 2]
  if slip then r.share, r.slowTill = slip.share, now + slip.ms end
end
local nextRivals = 0
local function rivalsStep(now, g)
  if now < nextRivals then return end
  nextRivals = now + 200
  local mine, place = left(race.i, race.lap, g), 1
  for _, r in ipairs(race.rivals) do
    if r.done then place = place + 1
    elseif not n("ENTITY::DOES_ENTITY_EXIST", r.car) or n("ENTITY::IS_ENTITY_DEAD", r.ped) or not n("PED::GET_VEHICLE_PED_IS_USING", r.ped, false) then r.out = true
    elseif not r.out then
      local p = pos3(r.car)
      if r.plan and fairStep(r, now, p) or r.out then       -- they stand, or have just given up
      elseif dist(p, race.t.cps[r.i]) < REACH + 6 then
        r.i = r.i + 1
        if r.i > #race.t.cps then
          if r.lap < race.laps then r.lap = r.lap + 1; r.i = 2
          else r.done, r.ms = true, now - race.start; vh.notify("Street race: " .. r.name .. " is through the finish") end
        end
        if not r.done then
          if r.plan then fairPassed(r, now) end
          drive(r)
        end
      elseif not r.plan and now - (r.at or 0) > 9000 then       -- stuck or pushed off: the task again; on its wheels first
        if n("ENTITY::GET_ENTITY_SPEED", r.car) < 2 then n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", r.car, true, 0, false) end
        drive(r)
      end
      if not r.done and not r.out and left(r.i, r.lap, p) < mine then place = place + 1 end
      if r.done then place = place + 1 end
    end
  end
  race.place = place
end

local startRace, callOff
if vh.read_file and vh.read_file("modes.lua") then
  M = load(vh.read_file("modes.lua"), "=modes")()(vh, {
    cfg = cfg, SKILLS = SKILLS, NAMES = NAMES, MAX_CPS = MAX_CPS, MAX_TRACKS = MAX_TRACKS, n = function(...) return n(...) end, me = me, car = car, dist = dist, pos3 = pos3, left = left, gone = gone,
    headingTo = headingTo, X = X, record = record, lapsOf = lapsOf, race = function() return race end, tracks = function() return tracks end, pick = function() return pick end,
    saveTracks = function() save(); pick = #tracks; rebuild() end, start = function(t) startRace(t) end, callOff = function(text) callOff(text) end,
    keep = function(sum) owed, own = owed + sum, own + sum; vh.store.set("owed", owed); vh.store.set("own", own) end,      -- paid with "Collect prize money"
    owe = function(sum, mine) owed, own = owed + sum, own + mine; vh.store.set("owed", owed); vh.store.set("own", own); payOut() end})
end
-- ---------------------------------------------------------------------------------------------------- racing
local nextScene = 0                              -- "event_running" every three seconds from the countdown on
local function endRace(text, over)               -- over: it came to an end; else it broke off
  if M and race and not over then M.broken(race) end
  if M and race then M.over(race) end
  clearRivals(true)
  if race and race.mark then vh.marker_remove(race.mark) end
  local named = race and race.fair and race.drawn
  race = nil
  if named then rebuild_() end                   -- their rows go
  if text then vh.notify(text) end
end
callOff = function(text)                          -- nobody's fault: a mission, an arrest. What you have put down comes back
  if not race then return end
  if M then M.back(race) end
  endRace(text, true)
end
local jobs = vh.read_file and vh.read_file("onejob.lua")
local O = jobs and load(jobs, "=onejob")()(vh, "street-race")      -- while you race nobody drops in, and no other job begins ("job_on")
if O then O.watch(function() return race ~= nil end, "race") end
startRace = function(which)
  local t = which or tracks[pick]
  if not t then return vh.notify("Street race: no track yet - 'New track: go' makes one") end
  if race then return vh.notify("Street race: a race is on - 'Give up the race' ends it") end
  if making then return end
  if rec then return vh.notify("Street race: finish the recording first") end
  if M and M.blocked() then return vh.notify("Street race: not during a mission") end
  if O and O.why() then return vh.notify("Street race: " .. O.why()) end      -- a fare in the car, a parcel on the seat: first that
  local laps = closedLoop(t) and cfg.laps or 1
  nextScene = 0                                  -- a new race is told at once, also right after the last one
  race = {t = t, state = "to_start", i = 1, lap = 1, laps = laps, splits = {0}, field = 0}      -- splits without a gap from 1 on: the store takes no other list
  local metres = trackLength(t) * laps
  race.fair, race.skill, race.limitOf, race.metres = cfg.fair and X ~= nil, cfg.skill, cfg.limit, metres      -- what you change on the way counts for the next one
  race.limit = math.floor((metres * 1.08 / LIMITS[cfg.limit][2] + 10) * 1000)
  race.pays = cfg.prizes and metres >= PRIZE_LENGTH
  race.want = M and M.begin(race, metres) or cfg.rivals
  crewList = {}
  race.asked = vh.ticks()
  vh.emit("crew_ask", {})
  race.mark = vh.marker_add(t.cps[1], "objective")
  if race.mark then vh.marker_name(race.mark, "Start: " .. t.name) end
  vh.notify("Street race: drive to the start of " .. t.name .. " (map marker) and stop there")
end

local function newRace()                       -- a track from here, and off you go
  local v = car()
  if not v then return vh.notify("Street race: get into a vehicle first") end
  if race then return vh.notify("Street race: a race is on - 'Give up the race' ends it") end
  if rec then return vh.notify("Street race: finish the recording first") end
  if making then return end
  making = true
  local from = ground(v)
  local loop = cfg.shape == 1 or cfg.shape == 3 and math.random(2) == 1
  vh.notify("Street race: looking for a track ...")
  vh.after(0, function()
    local t, why = buildTrack(from, from.h, LENGTHS[cfg.length], loop)
    making = false
    if not t then return vh.notify("Street race: no track from here - " .. why .. ". Try again on a bigger road") end
    made = t
    if car() then startRace(t) end
  end)
end
local function keepTrack()
  if not made then return vh.notify("Street race: no new track to keep") end
  for _, t in ipairs(tracks) do if t == made then return vh.notify("Street race: it is saved already") end end
  if #tracks >= MAX_TRACKS then return vh.notify("Street race: 20 tracks is the limit - delete one first") end
  made.name = "Track " .. (#tracks + 1)
  tracks[#tracks + 1] = made
  pick = #tracks
  save()
  rebuild()
  vh.notify("Street race: saved as " .. made.name)
end

local function drawCheckpoint(t, i, big)
  local c = t.cps[i]
  if not c then return end
  vh.draw_arrow3d(c.x, c.y, c.z + 0.05, c.h, {size = SIZES[cfg.size] * (big and 1.0 or 0.7), turn = big, style = "chevron", opacity = big and 1 or 0.6})
end

local function hud(text, split, limit, tasks)    -- one on each side: the line cuts its right end after 40 letters
  vh.task_line("race", {left = split, mid = text, right = limit})
  if tasks then vh.task_line("tasks", {left = tasks}) end
end

vh.on_frame(function()
  if not rec and not race then return end        -- nothing runs: the game is asked nothing
  local v = car()
  if rec then
    if not v then return end
    local g = ground(v)
    local d = dist(g, rec.last)
    if (d >= GAP or (d >= 40 and angleDiff(g.h, rec.lastH) >= BEND)) and #rec.cps < MAX_CPS then
      table.insert(rec.cps, g); rec.last = g; rec.lastH = g.h
    end
    hud(string.format("RECORDING  %d checkpoints", #rec.cps))
    return
  end
  if not race then return end
  local t, now = race.t, vh.ticks()
  if race.state ~= "to_start" and now >= nextScene then      -- the street, the traffic and a duel of Speed records keep away
    nextScene = now + 3000
    vh.emit("event_running", {id = "street-race"})
  end
  if not v then                                  -- pulled out by an arrest or a mission is not leaving
    local why = M and M.excuse()
    if why then return callOff(why) end
    race.outAt = race.outAt or now                -- thrown out, or out to push it: ten seconds to get back in. The clock of the race runs on
    local left = 10 - (now - race.outAt) // 1000
    if left > 0 and race.car and n("ENTITY::DOES_ENTITY_EXIST", race.car) and not n("ENTITY::IS_ENTITY_DEAD", race.car) then return hud("Back into your vehicle: " .. left .. " s") end
    return endRace("Street race: you left the vehicle - race over")
  end
  if race.outAt then
    race.outAt = nil
    if race.state == "run" and tostring(v) ~= tostring(race.car) then return endRace("Street race: another vehicle is another race - race over") end
  end
  race.car = v
  local g = ground(v)
  if race.state == "to_start" then
    drawCheckpoint(t, 1, true)
    if race.fair and race.want > 0 and not race.drawn and now - race.asked > 300 then drawField(race) end
    -- a moment for the Crew mod to answer: on a track made for you, you stand at the start already
    if dist(g, t.cps[1]) < REACH and now - race.asked > 300 and n("VEHICLE::IS_VEHICLE_STOPPED", v) then
      if race.want == 0 or race.rivals and not race.placing then race.state = "count"; race.go = vh.ticks() + 3000
      elseif not race.placing and now >= (race.look or 0) then      -- from a timer: a car takes the game a moment
        local mine = race
        mine.placing, mine.look = true, now + 3000
        vh.after(0, function()
          local room = race == mine and placeRivals(mine)
          mine.placing = false
          if race ~= mine then return end
          if room and mine.rivals then if M then M.lined(mine) end
          elseif not room and not mine.told then
            mine.told = true
            vh.notify("Street race: the starting line is blocked. Wait here, it starts as soon as there is room")
          end
        end)
      end
    end
  elseif race.state == "count" then
    local left = race.go - now
    drawCheckpoint(t, 2, true)
    if left > 0 then
      vh.draw_text(tostring(math.ceil(left / 1000)), 0.50, 0.40, 0.10, 0xF2F2F7FF, 1)
      if dist(g, t.cps[1]) > REACH * 2 then race.state = "to_start"; vh.notify("Street race: false start - back to the start") end
    else
      race.state = "run"; race.start = now; race.i = 2
      race.field = race.rivals and #race.rivals or 0
      race.tasks = race.pays and cfg.tasks and drawTasks(race.field) or {}
      if race.mark then vh.marker_move(race.mark, t.cps[2]) end
      for _, r in ipairs(race.rivals or {}) do if r.plan then r.goAt = now + r.plan.react else drive(r) end end
      vh.notify("GO!")
      if M then M.go(race) end
    end
  elseif race.state == "run" then
    local c = t.cps[race.i]
    drawCheckpoint(t, race.i, true)
    drawCheckpoint(t, race.i + 1, false)
    local elapsed = now - race.start
    if race.rivals then rivalsStep(now, g) end
    sample(v, g, now)
    local over = M and M.step(race, g)
    if over then return endRace(over) end
    local split, limit
    if dist(g, c) < REACH then
      local idx = (race.lap - 1) * #t.cps + race.i
      race.splits[idx] = elapsed
      local r = record(t, race.laps)
      local best = r.splits and r.splits[idx]
      if best then race.delta = elapsed - best end
      race.i = race.i + 1
      if race.i > #t.cps then
        if race.lap < race.laps then race.lap = race.lap + 1; race.i = 2; race.splits[idx + 1] = elapsed
        else
          local better = not r.best or elapsed < r.best
          if race.kind == "drift" then better = false      -- sideways is no best time
          elseif better then r = record(t, race.laps, true); r.best = elapsed; r.splits = race.splits; save() end
          local p, field = 1, race.field > 0 and race.field + 1 or nil
          for _, r in ipairs(race.rivals or {}) do if r.done then p = p + 1 end end
          local sum, words = prizes(elapsed, p)
          if race.kind ~= "drift" or not M then vh.notify(resultText(t.name, elapsed, p, field, not better and r.best or nil, race.pays, sum, words)) end
          if M then M.finish(race, elapsed, p, better); save() end
          rebuild()
          return endRace(nil, true)
        end
      end
      if race.mark then vh.marker_move(race.mark, t.cps[race.i]) end
    end
    if race.delta then split = string.format("%s%.2f s to your best", race.delta <= 0 and "-" or "+", math.abs(race.delta) / 1000) end
    split = M and M.left(race) or split
    local tasks
    if race.pays then
      local rest = race.limit - elapsed
      limit = rest > 0 and "Limit: " .. timeText(rest) .. " left" or "Over the time limit"
      for _, k in ipairs(race.tasks) do tasks = (tasks and tasks .. "  ·  " or "") .. taskText(k) end
    end
    hud(string.format("%s%s   CP %d/%d%s", race.place and ("P" .. race.place .. "/" .. (#race.rivals + 1) .. "   ") or "", timeText(elapsed), race.i - 1, #t.cps - 1, race.laps > 1 and ("   LAP " .. race.lap .. "/" .. race.laps) or ""), split, limit, tasks)
  end
end)
vh.on("crew_list", function(_, v) if type(v) == "table" and type(v.members) == "table" then crewList = v.members end end)
local function over()                             -- by its name, so that the test can end the mod in the middle
  if M then M.stop(race) end
  clearRivals(false)
  for r in pairs(leaving) do vh.delete(r.ped); vh.delete(r.car) end
  race = nil
end
vh.on_stop(function() over() end)
-- What was kept for you (the wallet was full, or the part went off with a stake of yours out) is paid when the part runs again. A full
-- wallet says so once more.
vh.after(8000, function() if owed >= 1 and not (vh.has("mission") and vh.mission()) then payOut() end end)
vh.on("player_died", function() if race then endRace("Street race: race over") end end)
vh.on("player_spawned", function()               -- a load, or the other one of the two
  if M then M.loaded(race) end
  if race then endRace("Street race: the race is called off", true) end
end)

-- ---------------------------------------------------------------------------------------------------- page
vh.on("places_ask", function()                   -- Map markers lists the starts and leads there
  local list = {}
  for _, t in ipairs(tracks) do
    local c = t.cps and t.cps[1]
    if c and #list < 24 then list[#list + 1] = {name = t.name, x = c.x, y = c.y, z = c.z} end
  end
  vh.emit("places", {from = "Races", list = list})
end)
page = vh.page("Street race")
rebuild = function()
  page:clear()
  page:section("Status")
  page:status("Now", function()
    if rec then return string.format("Recording, %d checkpoints", #rec.cps) end
    if making then return "Looking for a track" end
    if not race then return "No race" end
    return ({to_start = "Drive to the start", count = "Get ready", run = string.format("Racing%s", race.place and ", place " .. race.place or "")})[race.state] or "-"
  end)
  page:status("Best time here", function() local t = tracks[pick]; return t and timeText(record(t, lapsOf(t)).best) or "-" end)
  page:status("Length", function()
    local t = tracks[pick]
    if not t then return "-" end
    local d = trackLength(t)
    return (vh.units() == "imperial" and string.format("%.1f mi", d / 1609.344) or string.format("%.1f km", d / 1000)) .. (closedLoop(t) and ", a loop" or "")
  end)
  if M then M.pageKind(page) end
  page:section("New track, made for you")
  page:action("New track: go", newRace)
  page:help("Finds a track along the roads from where you are, a different one each time, and starts the race.")
  page:choice("Length of new tracks", {"Short, 2 km", "Medium, 4 km", "Long, 7 km"}, cfg.length, function(i) cfg.length = i; vh.store.set("cfg", cfg) end)
  page:choice("Shape", {"A loop", "From A to B", "Surprise me"}, cfg.shape, function(i) cfg.shape = i; vh.store.set("cfg", cfg) end)
  page:action("Race the new track again", function() if made then startRace(made) else newRace() end end)
  page:action("Keep the new track", keepTrack)
  page:section("Prizes")
  page:status("Won so far", function() return string.format("$%d, %d races, %d first", stats.earned, stats.races, stats.wins) end)
  page:toggle("Prize money", cfg.prizes, function(v) cfg.prizes = v; vh.store.set("cfg", cfg) end)
  page:help("$1,000 inside the time limit, $1,500 for each rival if you come first, $250 for each small task. From 1.5 km on.")
  page:choice("Time limit", {LIMITS[1][1], LIMITS[2][1], LIMITS[3][1]}, cfg.limit, function(i) cfg.limit = i; vh.store.set("cfg", cfg) end)
  page:toggle("Small tasks", cfg.tasks, function(v) cfg.tasks = v; vh.store.set("cfg", cfg) end)
  page:help("Two for each race, for example: reach a speed, drift, no crash, lead at half way.")
  if M then M.pagePrizes(page) end
  page:status("Kept for you", function() return "$" .. owed end)
  page:action("Collect prize money", function() if owed > 0 then payOut() else vh.notify("Street race: nothing to collect") end end)
  if M then M.pageLeague(page) end
  page:section("Race")
  names = {}
  for i, t in ipairs(tracks) do names[i] = string.format("%s (%d CP, best %s)", t.name, #t.cps, timeText(record(t, lapsOf(t)).best)) end
  if #names == 0 then names = {"(no track yet)"} end
  pick = math.max(1, math.min(pick, #names))
  page:choice("Track", names, pick, function(i) pick = i end)
  page:action("Race this track", function() startRace() end)
  page:action("Give up the race", function() if race then endRace("Street race: given up") end end)
  page:choice("Laps (on a loop)", {"1", "2", "3", "5"}, ({[1] = 1, [2] = 2, [3] = 3, [5] = 4})[cfg.laps] or 1, function(i)
    cfg.laps = ({1, 2, 3, 5})[i]; vh.store.set("cfg", cfg); rebuild()
  end)
  page:help("Each number of laps has a best time of its own.")
  page:section("Rivals")
  page:choice("How many", {"None", "1", "2", "3", "4", "5"}, cfg.rivals + 1, function(i) cfg.rivals = i - 1; vh.store.set("cfg", cfg) end)
  page:choice("How good", {SKILLS[1][1], SKILLS[2][1], SKILLS[3][1]}, cfg.skill, function(i) cfg.skill = i; vh.store.set("cfg", cfg) end)
  page:choice("Their cars", {"Like mine", "A mix"}, cfg.cars, function(i) cfg.cars = i; vh.store.set("cfg", cfg) end)
  page:toggle("Fair opponents (in testing)", cfg.fair, function(v) cfg.fair = v; vh.store.set("cfg", cfg) end)
  page:help("For the next race. How fast somebody is depends on the driver, the car and How good; it is settled before the start and never looks at you. They make mistakes, the weaker the more. Prizes and stakes: Relaxed pays half, Fast three quarters, Professional all. Off: as it was before.")
  for i, d in ipairs(race and race.fair and race.drawn or {}) do
    page:status("Strength: " .. d.name, function() return d.plan.strength .. " of 100" end)
  end
  page:toggle("My crew drives too (Crew mod)", cfg.crew, function(v) cfg.crew = v; vh.store.set("cfg", cfg) end)
  if M then M.pageNight(page); M.pageBeto(page) end
  page:section("Tracks")
  page:action("Record a new track", startRecording)
  page:action("Finish the track here", finishRecording)
  page:action("Rename the track", function()
    local t = tracks[pick]
    if not t then return end
    vh.ask_text("Track name", t.name, function(text) if text ~= "" then t.name = text; save(); rebuild() end end)
  end)
  page:action("Forget the best time", function() local t = tracks[pick]; if t then local r = record(t, lapsOf(t)); r.best = nil; r.splits = nil; save(); rebuild() end end)
  page:action("Delete the track", function()
    if race and race.t == tracks[pick] then endRace() end
    if tracks[pick] and tracks[pick] == made then made = nil end
    if tracks[pick] then table.remove(tracks, pick); save(); rebuild(); vh.notify("Street race: track deleted") end
  end)
  page:action("Turn the track round", function()
    local t = tracks[pick]
    if not t or race then return end
    if #tracks >= MAX_TRACKS then return vh.notify("Street race: 20 tracks is the limit - delete one first") end
    local back = {}
    for i = #t.cps, 1, -1 do local c = t.cps[i]; back[#back + 1] = {x = c.x, y = c.y, z = c.z, h = (c.h + 180) % 360} end
    for i = 1, #back - 1 do back[i].h = headingTo(back[i], back[i + 1]) end
    tracks[#tracks + 1] = {name = (t.name .. " (back)"):sub(1, 40), cps = back}
    pick = #tracks
    save()
    rebuild()
  end)
  page:help("Makes a new track that runs the other way, with a best time of its own.")
  if M then M.pageShare(page) end
  page:section("Look")
  page:choice("Arrow size", {"Small", "Medium", "Large"}, cfg.size, function(i) cfg.size = i; vh.store.set("cfg", cfg) end)
  page:section("Keys")
  page:key("new", "New track: go", nil, newRace)
  page:key("race", "Race this track", nil, function() startRace() end)
  page:key("rec", "Start / finish recording", nil, function() if rec then finishRecording() else startRecording() end end)
  page:info("Stop at the start to begin; leaving the car or dying ends the race. Up to 20 tracks of 100 checkpoints.")
end
rebuild()
