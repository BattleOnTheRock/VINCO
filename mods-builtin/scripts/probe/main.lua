-- Game probe. A mod of the test version alone (VINCO, PolyForm Noncommercial 1.0.0). For testers.
-- It asks the game for values the other parts build on and writes the answers to the log, and it has a row for each
-- open question that only a run in the game can settle. Nothing is changed until a row is pressed; the recorder in shops.lua only reads.
-- Most of these functions carry a name that was worked out from the program of build 1.0.2.1 (whose work
-- that was: CREDITS.md); how sure that name is stands behind each one.
-- The arguments and the kind of answer are from VINCO's own table of the game's functions.
--   Read        every group once, or every five seconds for two minutes
--   Driving     the six counters the Traffic rules part uses: for five minutes the screen says which one fired, so
--               that you see at once whether the label fits what you just did
--   Listen      writes down which recorded lines people near you really say, each once, with who and in what situation
--   Measure     puts people and things in front of you and writes down what the game does with them (measure.lua)
--   Questions   questions.lua lists what only the game can answer, run.lua answers what needs no player, one after the other
--   Shops       shops.lua notes which screen of the game each kind of shop opens and what things cost, while you walk through them
--   Try         changes your character or car and reads before and after: when a reading follows the change, the
--               name is right; when you see the change, the function does what its name says

local page = vh.page("Game probe")
local function n(name, ...) return vh.native(name, ...) end
local function call(name, ...) local ok, v = pcall(n, name, ...); if ok then return v end end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function carOf(ped) local v = ped and n("PED::GET_VEHICLE_PED_IS_USING", ped, false); return v and v ~= 0 and v or nil end
local SEASONS = {[0x6A4FDBC9] = "spring", [0x91F6D955] = "summer", [0x6C51F409] = "autumn", [0xAA4896AA] = "fall", [0x3EAC282A] = "winter"}

-- what to ask: label, function, what it takes, how sure the name is
local GROUPS = {
  {"body", {
    {"drunk level", "PED::_0xBC408BA01CA9B0AA", "ped", "_GET_PED_DRUNK_LEVEL, medium; the scripts test >= 1 and >= 2"},
    {"drunkness", "PED::_GET_PED_DRUNKNESS", "ped", "guide; the scripts compare with 0.4"},
    {"is drunk", "PED::_IS_PED_DRUNK", "ped", "guide"},
    {"wetness level", "PED::_0x0D0B08D30A857C71", "ped", "_GET_PED_WETNESS_LEVEL, verified"},
    {"wetness amount", "PED::_0x4C68AA237855126A", "ped", "_GET_PED_WETNESS_AMOUNT, verified"},
    {"sweat", "PED::_0x3EBFABE9D5A7677E", "ped", "_GET_PED_SWEAT, by behaviour"},
    {"dirt", "PED::_0xE9FD50E9639E69CC", "ped", "_GET_PED_DIRT_LEVEL, verified, medium"},
    {"breath under water", "PED::_0x25E96F6F9C85BA19", "ped", "_GET_PED_UNDERWATER_BREATH_REMAINING, consensus"},
    {"speed", "PED::_0x239BA7AE13BF1BFB", "ped", "_GET_PED_CURRENT_SPEED, consensus"},
    {"stamina", "PED::_GET_PED_STAMINA", "ped", "guide"},
    {"health", "ENTITY::GET_ENTITY_HEALTH", "ped", "corroborated"},
    {"camera shaking", "CAM::IS_GAMEPLAY_CAM_SHAKING", "none", "corroborated"},
  }},
  {"car", {
    {"speed", "ENTITY::GET_ENTITY_SPEED", "car", "corroborated"},
    {"road limit, m/s", "_UNNAMED::_0x0E2EAF351DD42328", "carb", "_GET_SEGMENT_SPEED_LIMIT_FOR_VEHICLE, checked in the program: -1 where a road has none"},
    {"engine health", "VEHICLE::GET_VEHICLE_ENGINE_HEALTH", "car", "corroborated; 0 to 1, checked in the program"},
    {"body health", "VEHICLE::GET_VEHICLE_BODY_HEALTH", "car", "corroborated; 0 to 1, checked in the program"},
    {"engine damage", "_UNNAMED::_0xC26C7E69CF94CBB1", "car", "_GET_VEHICLE_ENGINE_DAMAGE_LEVEL, consensus; 0 to 1"},
    {"engine running", "_UNNAMED::_0xD33613CFE552CF8A", "car", "GET_IS_VEHICLE_ENGINE_RUNNING, model-verified"},
    {"dirt", "VEHICLE::_0x08DEC77710F86AAA", "car", "GET_VEHICLE_DIRT_LEVEL, model-verified"},
    {"a tyre burst", "VEHICLE::_0xF6EEA69D3C3FC26A", "car", "_IS_VEHICLE_ANY_TYRE_BURST, medium"},
    {"handbrake", "VEHICLE::_0x2BDACD959D4223F0", "car", "_IS_VEHICLE_HANDBRAKE_ON, by behaviour"},
    {"health in per cent", "VEHICLE::_0x1721E2C44D50D142", "carb", "_GET_VEHICLE_PERCENT_HEALTH, medium"},
    {"top speed, m/s", "VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", "car", "corroborated"},
    {"a police vehicle", "_UNNAMED::_0x1A222320871FDED3", "car", "_IS_LAW_ENFORCEMENT_VEHICLE, medium"},
  }},
  {"law", {
    {"wanted level", "PLAYER::GET_PLAYER_WANTED_LEVEL", "ped", "corroborated"},
    {"pursuers", "MISC::_0x6CD3654A4EA32D06", "ped", "_GET_NUM_LAW_PURSUERS, consensus"},
    {"police aware of you", "_UNNAMED::_0xCCDE4ED762A365A5", "ped", "_ARE_ANY_LAW_PEDS_AWARE_OF_PED, consensus"},
    {"police lost you", "_UNNAMED::_0x67F550CEA2069617", "ped", "_HAS_LAW_LOST_TRACK_OF_PED, medium"},
    {"a dispatch nearby", "_UNNAMED::_0x2C0DA863D96CBF7C", "ped", "_HAS_PED_RECENT_LAW_DISPATCH_NEARBY, consensus"},
    {"wanted radius", "PLAYER::_0x3D2CC1941DB023F0", "player", "GET_WANTED_LEVEL_RADIUS, model-verified, medium"},
    {"wanted level disabled", "_UNNAMED::_0x607BEC74A4846816", "ped", "_IS_WANTED_LEVEL_DISABLED, medium"},
  }},
  {"driving", {                                   -- milliseconds since it last happened; one block of the player's record
    {"against the traffic", "PLAYER::_0x7BEA0023BBB4007C", "player", "GET_TIME_SINCE_PLAYER_DROVE_AGAINST_TRAFFIC, model-verified, medium"},
    {"ran a red light", "PLAYER::_0x1AD78A0216DC5A93", "player", "_GET_TIME_SINCE_PLAYER_RAN_RED_LIGHT, medium"},
    {"on the pavement", "PLAYER::_0x67F00F0822E9711A", "player", "GET_TIME_SINCE_PLAYER_DROVE_ON_PAVEMENT, model-verified, medium"},
    {"hit a vehicle", "PLAYER::_0x344BA8917949F47F", "player", "GET_TIME_SINCE_PLAYER_HIT_VEHICLE, model-verified, medium"},
    {"hit a person", "PLAYER::_0xA165B007F6008060", "player", "GET_TIME_SINCE_PLAYER_HIT_PED, model-verified, medium"},
    {"near miss", "PLAYER::_0x2914A92283CD0C67", "player", "_GET_TIME_SINCE_LAST_NEAR_MISS, medium"},
  }},
  {"world", {
    {"clock", "CLOCK::GET_CLOCK_HOURS", "none", "verified"},
    {"rain", "MISC::GET_RAIN_LEVEL", "none", "corroborated"},
    {"rain in the next hour", "MISC::_0x549A950E5103428F", "one", "_GET_RAINFALL_FORECAST_IN_HOURS, medium"},
    {"wind", "MISC::GET_WIND_SPEED", "none", "corroborated"},
    {"weather is cold", "MISC::_0x40221393C9671267", "none", "_GET_CURRENT_TEMPERATURE_IS_COLD, medium"},
    {"weather is normal", "MISC::_0x8633229BB9084E2F", "none", "_GET_CURRENT_TEMPERATURE_IS_NORMAL, medium"},
    {"weather is warm", "MISC::_0x95870E1A0ED5FA36", "none", "_GET_CURRENT_TEMPERATURE_IS_WARM, medium"},
    {"season", "_UNNAMED::_0xA8DEA12430B4DBDA", "season", "_GET_CURRENT_SEASON, medium: a name hash"},
    {"first person", "CAM::_0x6BA55EF6A2A154F5", "none", "_IS_IN_FULL_FIRST_PERSON_MODE, consensus"},
  }},
}
local answered = {}                               -- group -> "9 of 11 answered"
local function text(ok, v, kind)
  if not ok then return "failed" end
  if v == nil then return "nothing" end
  if type(v) == "boolean" then return tostring(v) end
  if kind == "season" and math.type(v) == "integer" then
    local h = v & 0xFFFFFFFF
    return SEASONS[h] or string.format("0x%08X", h)
  end
  if math.type(v) == "integer" then return tostring(v) end
  if type(v) == "number" then return string.format("%.3f", v) end
  return type(v)
end
local function read(r, ped, car)
  if r[3] == "ped" then return pcall(n, r[2], ped)
  elseif r[3] == "car" then return pcall(n, r[2], car)
  elseif r[3] == "carb" then return pcall(n, r[2], car, false)
  elseif r[3] == "player" then return pcall(n, r[2], n("PLAYER::GET_PLAYER_INDEX"))
  elseif r[3] == "one" then return pcall(n, r[2], 1.0) end
  return pcall(n, r[2])
end
local function ask(group, why)
  local ped = me()
  local car = carOf(ped)
  if not ped then return end
  local name, rows = group[1], group[2]
  if name == "car" and not car then answered[name] = "you are not in a vehicle"; return end
  local parts, got = {}, 0
  for _, r in ipairs(rows) do
    local ok, v = read(r, ped, car)
    if ok and v ~= nil then got = got + 1 end
    parts[#parts + 1] = r[1] .. " " .. text(ok, v, r[3])
  end
  answered[name] = got .. " of " .. #rows .. " answered"
  vh.log("probe: " .. name .. (why and " (" .. why .. ")" or "") .. ": " .. table.concat(parts, ", "))
end
local function askAll(why) for _, g in ipairs(GROUPS) do ask(g, why) end end
local function names()                            -- once per run: which function stands behind which label
  for _, g in ipairs(GROUPS) do
    local parts = {}
    for _, r in ipairs(g[2]) do parts[#parts + 1] = r[1] .. " = " .. r[2] .. " [" .. r[4] .. "]" end
    vh.log("probe: names, " .. g[1] .. ": " .. table.concat(parts, "; "))
  end
end
local namesTold, tried, running, left = false, false, nil, 0
local function start(why)
  if not namesTold then namesTold = true; names() end
  askAll(why)
end
local function twoMinutes()
  if running then return vh.notify("Game probe: already writing, " .. left * 5 .. " s to go") end
  start("start of two minutes")
  left = 24
  running = vh.every(5000, function()
    left = left - 1
    askAll(nil)
    if left <= 0 then
      vh.cancel(running)
      running = nil
      vh.notify("Game probe: two minutes are in the log")
    end
  end)
  vh.notify("Game probe: writing every 5 s for two minutes. Drive, run, swim, get wanted meanwhile")
end

-- the driving counters: say on the screen which one fired
local watch, watchLeft, hot, fired = nil, 0, {}, {}
local function driving()
  if watch then return vh.notify("Game probe: the driving test runs, " .. math.floor(watchLeft / 4) .. " s to go") end
  if not namesTold then namesTold = true; names() end
  watchLeft, hot, fired = 1200, {}, {}
  local stuck, first = {}, {}                     -- a counter that reads "just now" at the start has to be quiet once first
  for _, r in ipairs(GROUPS[4][2]) do
    local v = call(r[2], n("PLAYER::GET_PLAYER_INDEX"))
    first[#first + 1] = r[1] .. " " .. tostring(v)
    if type(v) == "number" and v >= 0 and v < 600 then hot[r[1]], stuck[r[1]] = true, true end
  end
  vh.log("probe: driving test started: five minutes, a line and a note on the screen whenever one of the six counters fires. At the start they read, in ms: " .. table.concat(first, ", "))
  watch = vh.every(250, function()
    watchLeft = watchLeft - 1
    local ped = me()
    local car = carOf(ped)
    local player = n("PLAYER::GET_PLAYER_INDEX")
    for _, r in ipairs(GROUPS[4][2]) do
      local v = call(r[2], player)
      local now = type(v) == "number" and v >= 0 and v < 600
      if now and not hot[r[1]] then
        fired[r[1]] = (fired[r[1]] or 0) + 1
        local speed, limit = car and n("ENTITY::GET_ENTITY_SPEED", car) or 0, car and call("_UNNAMED::_0x0E2EAF351DD42328", car, false) or nil
        vh.log(string.format("probe: driving: the counter labelled '%s' fired (%d ms ago; speed %.1f m/s, road limit %s; in a vehicle: %s)", r[1], v, speed,
          type(limit) == "number" and string.format("%.1f", limit) or "?", tostring(car ~= nil)))
        vh.notify("Game probe: the game counted '" .. r[1] .. "'. Is that what you just did?")
      end
      hot[r[1]] = now
      if not now then stuck[r[1]] = nil end
    end
    if watchLeft <= 0 then
      vh.cancel(watch)
      watch = nil
      local parts = {}
      for _, r in ipairs(GROUPS[4][2]) do parts[#parts + 1] = r[1] .. " " .. (fired[r[1]] or 0) end
      local never = {}
      for _, r in ipairs(GROUPS[4][2]) do if stuck[r[1]] then never[#never + 1] = r[1] end end
      vh.log("probe: driving test over, fired: " .. table.concat(parts, ", ") ..
        (#never > 0 and ("; read under 600 ms the whole time, so not a counter we can use: " .. table.concat(never, ", ")) or ""))
      vh.notify("Game probe: the driving test is over, see the log")
    end
  end)
  vh.notify("Game probe: five minutes. Run a red light, drive on the pavement, against the traffic, touch a car, pass one closely: one at a time")
end

-- change something, read before, a second later, and once more later when asked
local function try(what, change, late)
  local ped = me()
  if not ped then return end
  local group = what == "car" and GROUPS[2] or GROUPS[1]
  if what == "car" and not carOf(ped) then return vh.notify("Game probe: sit in a vehicle first") end
  tried = true
  if not namesTold then namesTold = true; names() end
  ask(group, "before")
  local note = change(ped, carOf(ped))
  vh.log("probe: changed: " .. note)
  vh.after(1200, function() ask(group, "after: " .. note); vh.notify("Game probe: " .. note .. ". Before and after are in the log") end)
  if late then vh.after(late, function() ask(group, math.floor(late / 1000) .. " s after: " .. note) end) end
end
local function body(label, change, late) page:action(label, function() try("body", change, late) end) end
-- What a row of "Try: the car you sit in" changed on a car does not stay with the car: touched[car as a text] = {car, [what] = the way
-- back}. A row that puts it right itself takes the note away. Until 2026-12-26 a car kept its misfiring engine, its grip, its top speed
-- and its empty tank when the part went off: only your character was put right.
local touched = {}
local function carBack()
  for key, t in pairs(touched) do
    if call("ENTITY::DOES_ENTITY_EXIST", t.car) == true then
      for what, back in pairs(t) do if what ~= "car" then pcall(back, t.car) end end
      vh.log("probe: the car a row had changed is as before")
    end
    touched[key] = nil
  end
end
-- what: which thing of the car the row changes; back(c) -> the function that undoes it, read before the change; without back the row itself puts it right
local function car(label, change, late, what, back)
  page:action(label, function()
    local c = carOf(me())
    if c and what then
      local t = touched[tostring(c)] or {car = c}
      touched[tostring(c)] = t
      if not back then t[what] = nil elseif t[what] == nil then t[what] = back(c) end
      local some = false
      for k in pairs(t) do some = some or k ~= "car" end
      if not some then touched[tostring(c)] = nil end
    end
    try("car", change, late)
  end)
end
local PACKS = {0xFA2CAD42, 0xD7D636E5, 0x44FEF28F}
local function shake(name)
  return function()
    n("CAM::SHAKE_GAMEPLAY_CAM", vh.joaat(name), 1.0)
    vh.after(5000, function() n("CAM::STOP_GAMEPLAY_CAM_SHAKING", true); vh.log("probe: shake " .. name .. " stopped") end)
    return "CAM::SHAKE_GAMEPLAY_CAM " .. name .. " at 1.0 for five seconds"
  end
end

-- The guided round (2026-12-22): the first run gave only the driving counters, because the parts that write the rest were off
-- and their rows are easy to miss. One row now does it all: it switches those parts on, makes one change after another, says
-- on the screen what to do and to look for, and takes Y or N as the answer. Where it stands is kept, so a round that the game
-- cut short goes on after the step it ended at. At the end every part is as it was before.
local FOR_ROUND = {"body-feel", "car-care", "traffic-law"}      -- Firefights is a mod of its own since 2026-12-30: nobody can switch it from here
local FX = vh.joaat("player_healthlow")
local function reset(ped)
  n("PED::_SET_PED_DRUNKNESS", ped, false, 0.0)
  n("PED::CLEAR_PED_WETNESS", ped)
  n("PED::SET_PED_SWEAT", ped, 0.0)
  n("PED::CLEAR_PED_BLOOD_DAMAGE", ped)
end
local function pack(i) return function(ped) n("PED::APPLY_PED_DAMAGE_PACK", ped, PACKS[i], 1.0, 1.0) end end
local function wash(ped) n("PED::CLEAR_PED_BLOOD_DAMAGE", ped) end
local function shaking(name) return function() n("CAM::SHAKE_GAMEPLAY_CAM", vh.joaat(name), 1.0) end end
local function still() n("CAM::STOP_GAMEPLAY_CAM_SHAKING", true) end
-- where: "foot" or "car"; secs: how long it stays; free: nothing is changed, you act yourself
local STEPS = {
  {"drunk", "foot", 10, "Walk a few steps: do you stagger?", function(p) n("PED::_SET_PED_DRUNKNESS", p, true, 0.6) end, function(p) n("PED::_SET_PED_DRUNKNESS", p, false, 0.0) end},
  {"soaked", "foot", 8, "Look at your clothes: are they wet?", function(p) n("PED::SET_PED_WETNESS_HEIGHT", p, 1.0); n("PED::_SET_PED_WETNESS_AMOUNT", p, 1.0) end, function(p) n("PED::CLEAR_PED_WETNESS", p) end},
  {"sweating", "foot", 8, "Look at your skin: does it shine?", function(p) n("PED::SET_PED_SWEAT", p, 1.0) end, function(p) n("PED::SET_PED_SWEAT", p, 0.0) end},
  {"blood pack 1", "foot", 8, "Turn the camera round you: do you see blood?", pack(1), wash},
  {"blood pack 2", "foot", 8, "Again: blood or dirt, and where?", pack(2), wash},
  {"blood pack 3", "foot", 8, "Again: blood or dirt, and where?", pack(3), wash},
  {"limp, flag 271", "foot", 10, "Walk a few steps: do you limp?", function(p) n("PED::SET_PED_CONFIG_FLAG", p, 271, true) end, function(p) n("PED::SET_PED_CONFIG_FLAG", p, 271, false) end},
  {"limp, injured walk", "foot", 10, "Walk a few steps: do you limp?", function(p) call("PED::_FAKE_SET_PED_LOCO_INJURED", p, true, 1.0) end, function(p) call("PED::_FAKE_SET_PED_LOCO_INJURED", p, false, 0.0) end},
  {"HAND_SHAKE", "foot", 6, "Does the view sway?", shaking("HAND_SHAKE"), still},
  {"DRUNK_SHAKE", "foot", 6, "Does the view sway?", shaking("DRUNK_SHAKE"), still},
  {"low-health look", "foot", 7, "Do the edges of the screen change?", function() call("GRAPHICS::_ANIMPOSTFX_PLAY_TAG", FX) end, function() call("GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", FX) end},
  {"engine at 0.3", "car", 12, "Drive: does the engine smoke or run badly?", function(_, c) n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", c, 0.3) end, function(_, c) n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", c, 1.0) end},
  {"misfiring", "car", 12, "Drive: does the engine stutter?", function(_, c) call("VEHICLE::_0xBC58A442E1F84703", c, true) end, function(_, c) call("VEHICLE::_0xBC58A442E1F84703", c, false) end},
  {"less grip", "car", 14, "Drive a bend: does the car slide more?", function(_, c) call("VEHICLE::_0x119635536CC86D8E", c, true) end, function(_, c) call("VEHICLE::_0x119635536CC86D8E", c, false) end},
  {"top speed -25 %", "car", 18, "Full throttle: is the car slower than usual?", function(_, c) n("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", c, -25.0) end, function(_, c) n("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", c, 0.0) end},
  {"indicator left", "car", 7, "Does the LEFT indicator blink?", function(_, c) n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, true, true) end, function(_, c) n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, true, false) end},
  {"indicator right", "car", 7, "Does the RIGHT indicator blink?", function(_, c) n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, false, true) end, function(_, c) n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, false, false) end},
  {"dirty car", "car", 8, "Is the car dirty?", function(_, c) n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", c, 1.0) end, function(_, c) n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", c, 0.0) end},
  {"empty tank", "car", 16, "Does the engine stop?", function(_, c) call("_UNNAMED::_0x27AF2B2CB362AC7B", c, 0.0) end, function(_, c) call("_UNNAMED::_0x27AF2B2CB362AC7B", c, 1.0) end},
  {"traffic rules", "car", 90, "Drive too fast past a police car. Do you get a ticket or stars?"},
  {"fire fight", "foot", 120, "Start a gun fight. Do they aim and fire differently than usual?"},
}
local guided = nil                                -- {i, phase, till, before}
local bundle = load(vh.read_file("better.lua"), "=better")()(vh)      -- the parts of Better Life
local function answer(what)
  if guided and guided.phase == "on" and not guided.answer then guided.answer = what end
end
local function roundOver(why)
  if not guided then return end
  local g = guided
  guided = nil
  vh.cancel(g.timer)
  local ped = me()
  if ped then
    if g.phase == "on" and STEPS[g.i][6] and (STEPS[g.i][2] == "foot" or carOf(ped)) then pcall(STEPS[g.i][6], ped, carOf(ped)) end
    pcall(reset, ped)
  end
  for id, was in pairs(g.parts) do if not was then bundle.switch(id, false) end end
  vh.store.set("round_was", nil)
  vh.log("probe: guided round: " .. why .. ". Answers: " .. (#g.answers > 0 and table.concat(g.answers, "; ") or "none"))
  vh.notify("Game probe: " .. why .. ". Everything is in the log")
end
local function guidedStep()
  local g, ped = guided, me()
  if not g or not ped or n("ENTITY::IS_ENTITY_DEAD", ped) then return end
  local now, step, car = vh.ticks(), STEPS[g.i], carOf(ped)
  if not step then vh.store.set("round", nil); return roundOver("the guided round is done") end
  local ready = (step[2] == "car") == (car ~= nil)
  if g.phase == "wait" then
    if not ready or now < g.till then return end
    vh.store.set("round", g.i)                    -- should the game end here, the next round starts behind it
    ask(step[2] == "car" and GROUPS[2] or GROUPS[1], "guided, before " .. step[1])
    vh.log("probe: guided " .. g.i .. " of " .. #STEPS .. ": " .. step[1] .. " on")
    if step[5] then
      local ok, err = pcall(step[5], ped, car)
      if not ok then vh.log("probe: guided: " .. step[1] .. " failed: " .. tostring(err)) end
    end
    g.phase, g.till, g.read, g.answer = "on", now + step[3] * 1000, now + 1200, nil
  elseif g.phase == "on" then
    if g.read and now >= g.read then g.read = nil; ask(step[2] == "car" and GROUPS[2] or GROUPS[1], "guided, after " .. step[1]) end
    if now < g.till and not (g.answer and not g.read) then return end
    if step[6] and (step[2] == "foot" or car) then pcall(step[6], ped, car) end
    local said = step[1] .. " = " .. (g.answer or "no answer")
    g.answers[#g.answers + 1] = said
    vh.log("probe: guided " .. g.i .. ": " .. said)
    g.i, g.phase, g.till = g.i + 1, "wait", now + 1500
  end
end
local function guidedStart(from)
  if guided then return roundOver("stopped by you at step " .. guided.i) end
  if not namesTold then namesTold = true; names() end
  guided = {i = from, phase = "wait", till = vh.ticks() + 2500, answers = {}, parts = {}}
  for _, id in ipairs(FOR_ROUND) do
    guided.parts[id] = bundle.running(id)
    if not guided.parts[id] then bundle.switch(id, true) end
  end
  vh.store.set("round_was", guided.parts)         -- should the game end meanwhile: put back at the next start
  guided.timer = vh.every(250, guidedStep)
  vh.log("probe: guided round started at step " .. from .. " of " .. #STEPS)
  vh.notify("Game probe: close the menu and follow the line at the top. Y = yes, N = no")
end
vh.on_frame(function()                            -- what to do now, at the top of the screen
  local g = guided
  local step = g and STEPS[g.i]
  if not step then return end
  local ped = me()
  if not ped then return end
  local inCar = carOf(ped) ~= nil
  local head = "Test " .. g.i .. " of " .. #STEPS .. ": " .. step[1]
  local line
  if g.phase == "on" then
    line = step[4] .. "   Y yes, N no" .. (g.answer and ("   (" .. g.answer .. ")") or ("   " .. math.max(0, math.ceil((g.till - vh.ticks()) / 1000)) .. " s"))
  elseif (step[2] == "car") ~= inCar then line = inCar and "Get out of the car for this one" or "Get into a car for this one"
  else line = "One moment" end
  vh.task_line("step", {left = head})
  vh.task_line("todo", {mid = line})
end)

-- ------------------------------------------------------------------------------------- listening: what do people say?
-- Off until it is switched on, and off again after a restart. Two people and you every 350 ms, each time others of those near
-- you. What somebody said last before we met them counts as "earlier": the situation it belongs to is not known.
local listen, turnOf, lastSaid, lastOrder = nil, 0, {}, {}
local lines = vh.store.get("lines", {})            -- "0x9C023ECA" -> {name, who, when, n}
local lineCount = 0
for _ in pairs(lines) do lineCount = lineCount + 1 end
local function when(p, you)                        -- in a few words what goes on
  local w = {}
  local function add(on, word) if on and on ~= 0 then w[#w + 1] = word end end
  local at = vh.aimed_entity()
  add(at and at == p and p ~= you, "aimed at")
  add(call("PED::IS_PED_IN_COMBAT", p, you), "fights you")
  add(call("ENTITY::IS_ENTITY_TOUCHING_ENTITY", p, you) and p ~= you, "touches you")
  add(carOf(p), p == you and "you drive" or "in a car")
  add(p ~= you and carOf(you), "you drive")
  local stars = call("PLAYER::GET_PLAYER_WANTED_LEVEL", you) or 0
  add(stars > 0, stars .. " stars")
  add((call("MISC::GET_RAIN_LEVEL") or 0) > 0.35, "rain")
  local hour = call("CLOCK::GET_CLOCK_HOURS") or 12
  add(hour < 5 or hour > 21, "night")
  add(vh.has("mission") and vh.mission() == true, "mission")
  return #w > 0 and table.concat(w, ", ") or "nothing special"
end
local function hear(p, you)
  local number, name = vh.last_line(p)
  local id = tostring(p)
  local before = lastSaid[id]
  if before == nil then
    lastOrder[#lastOrder + 1] = id
    if #lastOrder > 64 then lastSaid[table.remove(lastOrder, 1)] = nil end
  end
  lastSaid[id] = number or 0
  if not number or number == before then return end
  local key = string.format("0x%08X", number)
  local seen = lines[key]
  if seen and seen.when ~= "earlier" then return end           -- known, with its situation
  local now = before == nil and "earlier" or when(p, you)
  if seen and now == "earlier" or not seen and lineCount >= 600 then return end
  if not seen then lineCount = lineCount + 1 end
  local who = p == you and "you" or tostring(vh.model_name(vh.model_key(p)) or "?")
  lines[key] = {name = name, who = who, when = now}
  vh.store.set("lines", lines)
  vh.log("voice-learn: " .. key .. " " .. (name or "not known") .. " | " .. who .. " | " .. now)
end
local function listening(on)
  if listen then vh.cancel(listen); listen = nil end
  lastSaid, lastOrder = {}, {}
  if not on then return end
  if not (vh.has("last_line") and vh.has("nearby_people")) then return vh.notify("Game probe: this version cannot listen") end
  listen = vh.every(350, function()
    if vh.has("paused") and vh.paused() then return end
    local you = me()
    if not you then return end
    hear(you, you)
    local near = vh.nearby_people(30, 10)
    for i = 1, math.min(2, #near) do
      turnOf = turnOf % #near + 1
      hear(near[turnOf], you)
    end
  end)
  vh.notify("Game probe: listening. Walk about, each new line goes to the log once")
end

local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "probe")
local measure = load(vh.read_file("measure.lua"), "=measure")()(vh, S)
local QUESTIONS = load(vh.read_file("questions.lua"), "=questions")()
local places, arms = {}, {}
for line in (vh.read_file("places.txt") or ""):gmatch("[^\r\n]+") do
  local kind, x, y, z, name = line:match("^([^#|]+)|([^|]+)|([^|]+)|([^|]+)|(.+)$")
  if tonumber(x) and tonumber(y) then places[#places + 1] = {kind = kind, x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
end
for line in (vh.read_file("arms.txt") or ""):gmatch("[^\r\n]+") do
  local key, name = line:match("^(0x%x+)|([^|]+)|")
  if key then arms[#arms + 1] = {key = math.tointeger(tonumber(key)), name = name} end
end
local round = load(vh.read_file("run.lua"), "=run")()(vh, S, measure, QUESTIONS, places, arms)
local counters = {}                              -- where one buys: airfields, pads and docks are no shops
for _, p in ipairs(places) do if p.kind ~= "plane" and p.kind ~= "heli" and p.kind ~= "boat" and p.kind ~= "land" then counters[#counters + 1] = p end end
local shops = load(vh.read_file("shops.lua"), "=shops")()(vh, S, counters, arms, round, bundle)
shops.on = vh.store.get("recorder", true) == true
local evening = load(vh.read_file("evening.lua"), "=evening")()(vh, S, round, shops, bundle)
local asks, opens, with = vh.page("Open questions"), vh.page("What opens where"), vh.page("Round with you")
local alone = {}                                 -- the questions the round can answer one by one
for _, q in ipairs(QUESTIONS) do if q.kind == "auto" then alone[#alone + 1] = q end end
local pick = 1
local function tr(text) return vh.translate and vh.translate(text) or text end

local WORDS = {yes = "Yes", no = "No", open = "Still open"}
local function begin(o)
  local ok, why = round.start(o)
  vh.notify("Game probe: " .. (ok and "the round begins. Hands off until it says that it is done" or why))
end
local function buildAsks()
  asks:clear()
  asks:info("What only the running game can answer. The round does everything that needs no player: it puts people, animals and cars in front of you, takes you up into the air, into the sea and to the doors of shops, and brings you back. No stars can come of it and nothing of it stays.")
  asks:section("The round")
  asks:action("Answer what is still open", function() begin() end)
  asks:help("Hands off meanwhile. It stops at once when a mission begins or when you press the row below. What was answered with yes or no is left out. 25 minutes at most, press it again for the rest. SETTINGS > Release test asks the same and more, in two rounds.")
  asks:action("Stop the round", function() round.stop() end)
  asks:action("Ask everything again", function() begin({again = true}) end)
  local names = {}
  for i, q in ipairs(alone) do names[i] = "M" .. q.nr .. " " .. tr(q.title) end
  asks:choice("One question", names, pick, function(i) pick = i end)
  asks:action("Ask only this one", function() begin({only = alone[pick].nr}) end)
  asks:status("Now", function() return round.now and "M" .. round.now.nr .. ", " .. tr(round.now.title) or "not running" end)
  asks:status("Answers", function() local y, no, open = round.count() return string.format("%d yes, %d no, %d open", y, no, open) end)
  asks:status("Time it needs", function() return string.format("%d min", math.ceil(round.needs() / 60)) end)
  asks:section("With your help")
  asks:action("Put the gun away in ten seconds", function() round.coverByHand() end)
  asks:help("For M22: press it, close the menu, draw a gun and take cover. The gun is put away by itself and the answer noted.")
  asks:section("The questions")
  for _, q in ipairs(QUESTIONS) do
    asks:status("M" .. q.nr .. " " .. tr(q.title), function() local v, text = round.of(q) return tr(WORDS[v]) .. ": " .. tr(text) end)
    asks:help(tr(q.q) .. "\n" .. tr(q.how) .. "\n" .. tr("Yes when:") .. " " .. tr(q.yes) .. "\n" .. tr("Needed for:") .. " " .. tr(q.who))
  end
end
local function buildOpens()
  opens:clear()
  opens:info("Walk through the shops as you like and buy one thing in each. Which screen of the game opens, what it costs and what you get is noted by itself.")
  opens:toggle("Note what opens where", shops.on, function(on) shops.on = on; vh.store.set("recorder", on) end)
  opens:help("Only reads: a second apart, a few things at a time. Off: nothing is read.")
  opens:status("The last visit", function() return shops.last or "none yet" end)
  opens:status("Open now", function() local l = shops.open() return #l > 0 and table.concat(l, " ") or "none" end)
  opens:status("Your bag", function() return shops.counting() end)
  opens:section("Still missing")
  local seen = {}
  for _, k in ipairs(shops.kinds) do
    if shops.seen[k[1]] then seen[#seen + 1] = k
    else
      opens:action(k[2], function() shops.lead(k[1]) end)
      opens:help("Marks the nearest one on the map.")
    end
  end
  if #seen == #shops.kinds then opens:info("Nothing: you have been to every kind.") end
  opens:section("Seen")
  for _, k in ipairs(seen) do opens:status(k[2], function() return shops.seen[k[1]] or "-" end) end
  if #seen == 0 then opens:info("Nothing yet.") end
end
shops.changed = buildOpens

with:info("The few questions that need you. The line at the top says what to do: Y answers yes or goes on, N answers no or leaves it out. Take your time, it waits.")
with:info("Once you save the game yourself and load that save again. Nothing here saves or loads by itself.")
with:action("Begin or go on", function() local ok, why = evening.start() if not ok then vh.notify("Game probe: " .. why) end end)
with:help("About 25 minutes. It goes on at the step where it stopped, also after a restart of the game.")
with:action("Stop here", function() evening.stop() end)
with:action("From the beginning", function() evening.stop() evening.start(true) end)
with:status("Now", function() return evening.now and string.format("%d of %d", evening.now, #evening.steps) or "not running" end)

local function build()
  page:clear()
  page:info("For testers: the answers go to the log (VINCO/logs). Nothing is changed until you press a row.")
  page:section("Questions only the game can answer")
  page:link("Open questions", asks)
  page:help("The list with its answers, and the round that answers what needs no player.")
  page:link("Round with you", with)
  page:help("Twelve steps that need you: cover, the horn twice, a drive, four full stops, a parked car, one save and one load, a room, the shops, a mission.")
  page:link("What opens where", opens)
  page:help("Notes which screen each kind of shop opens and what things cost there, while you walk through the shops.")
  page:section("Guided round: everything in one go")
  page:action("Start or stop the guided round", function() guidedStart(1) end)
  page:help("About eight minutes. It switches on the parts that are being tested, makes one change after another and says at the top of the screen what to look for. Answer with Y or N. Half of it on foot, half in a car. Afterwards the parts are as they were.")
  page:key("probe_yes", "Answer yes", "Y", function() answer("yes") evening.answer("yes") end)
  page:key("probe_no", "Answer no", "N", function() answer("no") evening.answer("no") end)
  local at = tonumber(vh.store.get("round")) or 0
  if at > 0 and at < #STEPS then
    page:action("Go on after step " .. at .. " (" .. STEPS[at][1] .. ")", function() guidedStart(at + 1) end)
    page:help("The last round ended there. If the game ended with it, this step is the one to tell us about.")
  end
  page:status("Now", function() return guided and STEPS[guided.i] and (guided.i .. " of " .. #STEPS .. ": " .. STEPS[guided.i][1]) or "not running" end)
  page:section("Read")
  page:action("Read everything once", function() start("by hand"); vh.notify("Game probe: read, see the log") end)
  page:action("Write two minutes to the log", twoMinutes)
  page:help("One reading of every group every five seconds. Do meanwhile what the values are about: sprint, swim, drive fast, get the police after you.")
  for _, g in ipairs(GROUPS) do
    local name = g[1]
    page:status(name:sub(1, 1):upper() .. name:sub(2), function() return answered[name] or "not read yet" end)
  end
  page:section("Measure: people and things")
  for _, r in ipairs(measure.rows) do
    page:action(r.label, function() measure.start(r.id) end)
    page:help(r.help)
  end
  page:status("Measuring", function() return measure.busy or "nothing" end)
  page:status("Paid by the mods so far", function() return measure.earned() end)
  page:section("Listen: what do people say?")
  page:toggle("Learn what people say", listen ~= nil, listening)
  page:help("Writes the number of each recorded line somebody near you or you yourself says to the log, once each, with who it was and what was going on. Go where people talk: bump into them, aim, drive, wait for rain. Off again after a restart.")
  page:status("Lines so far", function() return lineCount .. (listen and ", listening" or "") end)
  page:action("Write all lines to the log", function()
    for key, l in pairs(lines) do vh.log("voice-learn: " .. key .. " " .. (l.name or "not known") .. " | " .. l.who .. " | " .. l.when) end
    vh.notify("Game probe: " .. lineCount .. " lines are in the log")
  end)
  page:section("Driving: which counter is which")
  page:action("Driving test (five minutes)", driving)
  page:help("Do one thing at a time: a red light, the pavement, against the traffic, touch another car, pass one closely. The screen says what the game counted. Tell us where the label did not fit.")
  page:status("Fired so far", function()
    local parts = {}
    for _, r in ipairs(GROUPS[4][2]) do if (fired[r[1]] or 0) > 0 then parts[#parts + 1] = r[1] .. " " .. fired[r[1]] end end
    return #parts > 0 and table.concat(parts, ", ") or (watch and "nothing yet" or "the test is not running")
  end)

  page:section("Try: the car you sit in")
  local function full() return function(c) call("_UNNAMED::_0x27AF2B2CB362AC7B", c, 1.0) end end      -- the game does not say how full it was: full, as the guided round leaves it
  car("Tank at 5 %", function(_, c) call("_UNNAMED::_0x27AF2B2CB362AC7B", c, 0.05); return "the game's tank at 0.05 (_SET_PETROL_LEVEL_FRACTION)" end, nil, "tank", full)
  car("Tank empty", function(_, c) call("_UNNAMED::_0x27AF2B2CB362AC7B", c, 0.0); return "the game's tank at 0 (_SET_PETROL_LEVEL_FRACTION)" end, 15000, "tank", full)
  car("Tank full", function(_, c) call("_UNNAMED::_0x27AF2B2CB362AC7B", c, 1.0); return "the game's tank at 1.0 (_SET_PETROL_LEVEL_FRACTION)" end, nil, "tank")
  page:help("Look at the fuel gauge of the speedometer widget. With an empty tank: does the engine stop, can you start it again? 'engine running' is read again after 15 seconds.")
  car("Engine at 0.3", function(_, c) n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", c, 0.3); return "VEHICLE::SET_VEHICLE_ENGINE_HEALTH 0.3" end, nil, "engine", function(c)
    local was = tonumber(call("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", c)) or 1.0
    return function(v) n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", v, was) end
  end)
  car("Engine at 1.0", function(_, c) n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", c, 1.0); return "VEHICLE::SET_VEHICLE_ENGINE_HEALTH 1.0" end, nil, "engine")
  page:help("At 0.3 the engine should smoke or run badly, and 'engine health' in the log should read 0.300.")
  local function off(name, ...) local rest = {...} return function() return function(c) call(name, c, table.unpack(rest)) end end end
  local function dark() return function(c) call("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, true, false); call("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, false, false) end end
  car("Misfiring on", function(_, c) call("VEHICLE::_0xBC58A442E1F84703", c, true); return "SET_VEHICLE_CAN_ENGINE_MISSFIRE on" end, nil, "misfire", off("VEHICLE::_0xBC58A442E1F84703", false))
  car("Misfiring off", function(_, c) call("VEHICLE::_0xBC58A442E1F84703", c, false); return "SET_VEHICLE_CAN_ENGINE_MISSFIRE off" end, nil, "misfire")
  car("Less grip on", function(_, c) call("VEHICLE::_0x119635536CC86D8E", c, true); return "SET_VEHICLE_REDUCE_GRIP on" end, nil, "grip", off("VEHICLE::_0x119635536CC86D8E", false))
  car("Less grip off", function(_, c) call("VEHICLE::_0x119635536CC86D8E", c, false); return "SET_VEHICLE_REDUCE_GRIP off" end, nil, "grip")
  car("Top speed -25 %", function(_, c) n("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", c, -25.0); return "VEHICLE::MODIFY_VEHICLE_TOP_SPEED -25" end, nil, "top", off("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", 0.0))
  car("Top speed as built", function(_, c) n("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", c, 0.0); return "VEHICLE::MODIFY_VEHICLE_TOP_SPEED 0" end, nil, "top")
  car("Indicator left", function(_, c) n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, true, true); return "indicator, side 1 (left) on" end, nil, "lights", dark)
  car("Indicator right", function(_, c) n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, false, true); return "indicator, side 0 (right) on" end, nil, "lights", dark)
  car("Indicators off", function(_, c)
    n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, true, false); n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", c, false, false)
    return "indicators off"
  end, nil, "lights")
  car("Dirty car", function(_, c) n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", c, 1.0); return "VEHICLE::SET_VEHICLE_DIRT_LEVEL 1.0" end, nil, "dirt", function(c)
    local was = tonumber(call("VEHICLE::_0x08DEC77710F86AAA", c)) or 0.0      -- GET_VEHICLE_DIRT_LEVEL, as the rows above read it
    return function(v) n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", v, was) end
  end)
  car("Clean car", function(_, c) n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", c, 0.0); return "VEHICLE::SET_VEHICLE_DIRT_LEVEL 0.0" end, nil, "dirt")

  page:section("Try: your character")
  body("Drunk for a moment", function(ped) n("PED::_SET_PED_DRUNKNESS", ped, true, 0.6); return "PED::_SET_PED_DRUNKNESS on, 0.6" end)
  body("Sober again", function(ped) n("PED::_SET_PED_DRUNKNESS", ped, false, 0.0); return "PED::_SET_PED_DRUNKNESS off" end)
  body("Soaked", function(ped)
    n("PED::SET_PED_WETNESS_HEIGHT", ped, 1.0); n("PED::_SET_PED_WETNESS_AMOUNT", ped, 1.0)
    return "PED::SET_PED_WETNESS_HEIGHT 1.0 and _SET_PED_WETNESS_AMOUNT 1.0"
  end, 30000)
  body("Dry", function(ped) n("PED::CLEAR_PED_WETNESS", ped); return "PED::CLEAR_PED_WETNESS" end)
  page:help("'Soaked' is read again after 30 seconds: does the game dry you by itself?")
  body("Sweating", function(ped) n("PED::SET_PED_SWEAT", ped, 1.0); return "PED::SET_PED_SWEAT 1.0" end)
  body("No sweat", function(ped) n("PED::SET_PED_SWEAT", ped, 0.0); return "PED::SET_PED_SWEAT 0.0" end)
  for i, hash in ipairs(PACKS) do
    body("Blood pack " .. i, function(ped) n("PED::APPLY_PED_DAMAGE_PACK", ped, hash, 1.0, 1.0); return string.format("PED::APPLY_PED_DAMAGE_PACK 0x%08X at 1.0", hash) end)
  end
  body("Wash the blood off", function(ped) n("PED::CLEAR_PED_BLOOD_DAMAGE", ped); return "PED::CLEAR_PED_BLOOD_DAMAGE" end)
  page:help("The three packs the game's own scripts use most. What does each one show on your character?")
  body("Limp: flag 271 on", function(ped) n("PED::SET_PED_CONFIG_FLAG", ped, 271, true); return "ped flag 271 (ForceInjuredMovement) on" end)
  body("Limp: flag 271 off", function(ped) n("PED::SET_PED_CONFIG_FLAG", ped, 271, false); return "ped flag 271 off" end)
  body("Limp: injured walk on", function(ped) call("PED::_FAKE_SET_PED_LOCO_INJURED", ped, true, 1.0); return "PED::_FAKE_SET_PED_LOCO_INJURED on, 1.0" end)
  body("Limp: injured walk off", function(ped) call("PED::_FAKE_SET_PED_LOCO_INJURED", ped, false, 0.0); return "PED::_FAKE_SET_PED_LOCO_INJURED off" end)

  page:section("Try: the screen")
  body("Sway: HAND_SHAKE for five seconds", shake("HAND_SHAKE"))
  body("Sway: DRUNK_SHAKE for five seconds", shake("DRUNK_SHAKE"))
  page:help("'camera shaking' in the log says whether the game took the name. How strong is it at 1.0?")
  body("The game's low-health look for eight seconds", function()
    local fx = vh.joaat("player_healthlow")
    local was = call("GRAPHICS::_ANIMPOSTFX_IS_STACKHASH_PLAYING", fx)
    call("GRAPHICS::_ANIMPOSTFX_PLAY_TAG", fx)
    local is = call("GRAPHICS::_ANIMPOSTFX_IS_STACKHASH_PLAYING", fx)
    vh.after(8000, function() call("GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", fx); vh.log("probe: player_healthlow stopped") end)
    return "screen effect player_healthlow: playing before = " .. tostring(was) .. ", after = " .. tostring(is)
  end)
  page:help("Each row reads its group, makes the change, and reads again a second later. Look at the screen, the character or the car too: does it show?")
end
build()
buildAsks()
buildOpens()
local left_on = vh.store.get("round_was")
if type(left_on) == "table" then
  for id, was in pairs(left_on) do if not was then bundle.switch(id, false) end end
  vh.store.set("round_was", nil)
  vh.log("probe: the last guided round did not end by itself, its parts are switched back")
end
local function over()                             -- by its name, so that the test can end the mod in the middle
  roundOver("stopped, the part was switched off")
  if running then vh.cancel(running); running = nil end
  if watch then vh.cancel(watch); watch = nil end
  if listen then vh.cancel(listen); listen = nil end
  local ped = tried and me()                      -- what a row has tried on you does not stay
  if ped then reset(ped); still(); n("GRAPHICS::_ANIMPOSTFX_STOP_STACKHASH_POSTFX", FX) end
  carBack()                                       -- nor on the car
end
vh.on_stop(function() over() end)
vh.on("player_spawned", carBack)                 -- after a death the car may still stand there; after a load it is gone, and so is the note
