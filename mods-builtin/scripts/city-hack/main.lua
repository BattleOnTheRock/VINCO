-- City hack: the phone against the city. Stall the engine of a car, set off its alarm, upset a cash machine. Built-in mod of VINCO
-- (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. In testing: not seen in the game yet.
--   a hack      costs battery (four, one comes back every two hours of the game) and leaves a trace, 0 to 100, six less each hour
--   the signal  a row of digits is shown for a moment, then you pick it out of three. A mistake costs battery and leaves more trace
--   the trace   from 60 on each hack may be followed back: a star, and an entry with whoever keeps a record
--   ranks       five: longer and further, police cars from the third on, all cars around you from the fourth on
--   left alone  cars of a mission or of another mod, yours, trains, boats, and whatever is in the air. No car is held with its driver in
--               danger: the engine is off, the brakes and the steering are not
--   machines    machines.txt: real places. The game's own machine goes on working, only this mod pays nothing there for two days
-- While you are in a mission, nothing of it works.

local ID = "city-hack"
local function n(name, ...) return vh.native(name, ...) end
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local MACHINES = {}
for line in (vh.read_file("machines.txt") or ""):gmatch("[^\r\n]+") do
  local x, y, z = line:match("^atm|(-?[%d.]+)|(-?[%d.]+)|(-?[%d.]+)|")
  if x then MACHINES[#MACHINES + 1] = {id = x .. "|" .. y, x = tonumber(x), y = tonumber(y), z = tonumber(z)} end
end
local RANKS = {{0, "Curious"}, {8, "Script kid"}, {25, "Tinkerer"}, {60, "Ghost"}, {120, "Architect"}}
local FULL, REFILL, FADE, HOT = 4, 120, 6, 60    -- battery; minutes of the game for one of it; trace gone in an hour; where it gets dangerous
local KINDS = {
  stall = {what = "Stall the engine", power = 1, trace = 12, digits = 4},
  alarm = {what = "Set off the alarm", power = 1, trace = 8, digits = 3},
  all = {what = "Stall every car around you", power = 3, trace = 35, digits = 5, rank = 4},
  machine = {what = "Make it drop some notes", power = 2, trace = 30, digits = 5},
}
local cfg
local my = vh.store.get("my", {})
if type(my) ~= "table" then my = {} end
my.done, my.earned, my.battery, my.trace = tonumber(my.done) or 0, tonumber(my.earned) or 0, tonumber(my.battery) or FULL, tonumber(my.trace) or 0
if type(my.machines) ~= "table" then my.machines = {} end
local held = {}                                  -- cars that are held: {car, till, alarm}
local asking                                     -- the question that is open: its id
local quietTill = 0
local shows                                      -- the timer that shows the signal

local function say(text) vh.notify("City hack: " .. text) end
local function log(...) vh.log(ID .. ": " .. string.format(...)) end
local function save() vh.store.set("my", my) end
local function rank() local r = 1 for i, x in ipairs(RANKS) do if my.done >= x[1] then r = i end end return r end
local function reach() return 25 + 10 * rank() end
local function seconds() return 5 + 2 * rank() end
local function able()
  local p = S.me()
  return p ~= nil and S.alive(p) and not vh.paused() and vh.mission() == false and S.engaged() ~= "custody"      -- in a cell the phone is with your things
end
local function age()                             -- battery comes, the trace goes, by the clock of the game
  local now = S.minute()
  local gone = now - (my.at or now)
  if gone ~= 0 or not my.at then my.at = now end
  if gone <= 0 then return end                   -- the same minute, or an older save
  my.battery = math.min(FULL, my.battery + gone / REFILL)
  my.trace = math.max(0, my.trace - gone * FADE / 60)
end

-- ---------------------------------------------------------------------------------------------------- what can be reached
local function isPolice(car) local name = string.lower(vh.model_name(vh.model_key(car) or 0) or "") return name:find("polic") ~= nil or name:find("sheriff") ~= nil or name:find("swat") ~= nil end
local function ours(car) for _, h in ipairs(held) do if h.car == car then return true end end return false end
local function open(car)                         -- may this one be touched; else why not
  local me, key = S.me(), vh.model_key(car) or 0
  if not S.there(car) or n("ENTITY::IS_ENTITY_DEAD", car) then return false, "it is gone" end
  if n("PED::GET_VEHICLE_PED_IS_USING", me, false) == car then return false, "that is your own" end
  if not ours(car) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", car) then return false, "it is protected" end      -- one we hold is called that, too
  local driver = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1)      -- somebody of the story drives it: theirs, mission or not
  if driver ~= nil and driver ~= 0 and vh.has("story_person") and vh.story_person(driver) == true then return false, "it is protected" end
  if n("VEHICLE::IS_THIS_MODEL_A_BOAT", key) or n("VEHICLE::IS_THIS_MODEL_A_TRAIN", key) or (n("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false) or 0) > 4 then return false, "it has no signal" end
  if isPolice(car) and rank() < 3 then return false, "a police car is too well guarded for you" end
  return true
end
local function carAhead()                        -- the one you aim at, else the one nearest to the middle of the picture
  local aimed = vh.aimed_entity(800)
  local here, best, score = S.pos(S.me()), nil, 1e9
  for _, car in ipairs(vh.nearby_vehicles(reach(), 24) or {}) do
    if S.there(car) then
      local p = S.pos(car)
      if aimed ~= nil and car == aimed then return car end
      local x, y = nil, nil
      if ours(car) or not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", car) then x, y = vh.world_to_screen(p.x, p.y, p.z + 0.5) end
      if x and x > 0.25 and x < 0.75 and y > 0.1 and y < 0.95 then
        local s = math.abs(x - 0.5) * 100 + S.far(p, here) * 0.4
        if s < score then best, score = car, s end
      end
    end
  end
  return best
end
local function machineHere()
  local at = S.pos(S.me())
  for _, m in ipairs(MACHINES) do if math.sqrt((m.x - at.x) ^ 2 + (m.y - at.y) ^ 2) <= 6 and math.abs(m.z - at.z) < 8 then return m end end
end

-- ---------------------------------------------------------------------------------------------------- what it does
-- The engine alone is not enough: with it off a car only fell from 49 to 36 mph in eight seconds (measured on 2026-12-25). So it brakes, too, softly.
local function stall(car)
  n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true)
  local speed = n("ENTITY::GET_ENTITY_SPEED", car) or 0
  if speed > 0.5 then n("VEHICLE::BRING_VEHICLE_TO_HALT", car, math.max(5.0, speed * 1.5), 1, false, false) end
end
local function letBack(h)
  if not S.there(h.car) then return end
  if h.alarm then n("VEHICLE::SET_VEHICLE_ALARM", h.car, false) return end
  local driver = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", h.car, -1)
  n("VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", h.car)
  if driver ~= nil and driver ~= 0 then n("VEHICLE::SET_VEHICLE_ENGINE_ON", h.car, true, false, false)
  else n("VEHICLE::SET_VEHICLE_ENGINE_ON", h.car, false, true, false) end      -- it stays off, and starts again for whoever gets in
end
local function letGo(h)                          -- h is off the list already
  letBack(h)
  if not ours(h.car) then vh.release(h.car) end  -- the engine and the alarm of one car are two entries; also said of one that is gone
end
local function letAllGo() while #held > 0 do letGo(table.remove(held)) end end
local function hold(car, ms, alarm)              -- the game does not clear it away meanwhile. No: why, in the words of the mod
  for _, h in ipairs(held) do if h.car == car and h.alarm == alarm then h.till = vh.ticks() + ms return true end end
  if not ours(car) then
    local ok, why = vh.adopt(car)
    if not ok then log("a car is not ours to hold: %s", tostring(why)) return false, why == "gone" and "it is gone" or "it is protected" end
  end
  held[#held + 1] = {car = car, till = vh.ticks() + ms, alarm = alarm}
  return true
end
vh.every(300, function()
  if #held == 0 then return end
  local now, story = vh.ticks(), vh.mission() ~= false
  local me = S.me()
  local mine = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false) or nil      -- you got into it: yours now, and yours are left alone
  for i = #held, 1, -1 do
    local h = held[i]
    if story or now >= h.till or not S.there(h.car) or mine ~= nil and mine == h.car then table.remove(held, i) letGo(h)
    elseif not h.alarm then stall(h.car) end      -- the driver starts it again and again
  end
end)
local function followed(what)                    -- the trace was long enough
  my.trace = 25
  log("followed back: %s", what)
  say("they traced you. Get away from here")
  vh.emit("police_called", {from = ID})
  vh.emit("offence", {id = ID .. "-" .. S.minute(), from = ID, what = "breaking into a computer", grade = 2, seen = "camera", evidence = 55, area = S.area(), day = S.day()})
  S.deed("hack", {points = -2, seen = "camera"})
  local p = S.me()
  if p and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) < 1 then n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", p, 1) end
end
local function count(kind)
  local before = rank()
  my.done = my.done + 1
  save()
  vh.emit("city_hack", {what = kind, trace = my.trace // 1, rank = rank()})
  if rank() > before then say(string.format("you are a %s now: %d s, %d m", RANKS[rank()][2], seconds(), reach())) end
end
local DO = {}
function DO.stall(car)
  local ok, why = open(car)
  if ok then ok, why = hold(car, seconds() * 1000) end
  if not ok then return false, why end
  stall(car)
  return true, "the engine is off for " .. seconds() .. " s"
end
function DO.alarm(car)
  local ok, why = open(car)
  if ok then ok, why = hold(car, 20000, true) end
  if not ok then return false, why end
  n("VEHICLE::SET_VEHICLE_ALARM", car, true)
  vh.after(700, function() if S.there(car) then log("alarm asked for, the game says %s", tostring(n("VEHICLE::IS_VEHICLE_ALARM_ACTIVATED", car))) end end)
  return true, "the alarm goes off"
end
function DO.all()
  local c = 0
  for _, car in ipairs(vh.nearby_vehicles(40, 16) or {}) do
    if c < 8 and open(car) and hold(car, seconds() * 1000) then
      c = c + 1
      n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true)
    end
  end
  if c == 0 then return false, "no car around you has a signal" end
  return true, c .. " cars stand still"
end
function DO.machine(m)
  local sum = 20 * math.random(2, 4 + 2 * rank())
  local ok, why = vh.cash_add(sum, "A cash machine")
  if not ok then return false, tostring(why) end
  for id, day in pairs(my.machines) do if S.day() >= day then my.machines[id] = nil end end
  my.machines[m.id], my.earned = S.day() + 2, my.earned + sum
  vh.emit("income", {from = ID, what = "a cash machine", sum = sum, kind = "dark", t = S.minute()})
  S.deed("theft", {points = -1, seen = "camera"})
  return true, "it drops $" .. sum
end

-- ---------------------------------------------------------------------------------------------------- the signal
local function code(digits, not_)                -- a row of digits; not_: like that one, with one or two of them changed
  local out = {}
  for i = 1, digits do out[i] = not_ and not_[i] or math.random(0, 9) end
  if not_ then
    local i = math.random(digits)
    out[i] = (out[i] + math.random(1, 9)) % 10
  end
  return out
end
-- done(right, void), once. void: nobody's mistake. The question could not be put, or the game took it away (a scene, a call).
local VOID = {gone = true, scene = true, unseen = true}
local function signal(digits, done)
  if not cfg.game then return done(true) end
  local right = code(digits)
  local a, b = code(digits, right), nil
  repeat b = code(digits, right) until table.concat(b) ~= table.concat(a)
  local list = {{id = "right", text = table.concat(right, " ")}, {id = "a", text = table.concat(a, " ")}, {id = "b", text = table.concat(b, " ")}}
  for i = 3, 2, -1 do local j = math.random(i) list[i], list[j] = list[j], list[i] end
  local till = vh.ticks() + 2600
  shows = vh.every(100, function()
    local left = till - vh.ticks()
    if left > 0 then return vh.task_line(ID, {left = "Signal", mid = table.concat(right, " "), progress = left / 2600}) end
    vh.cancel(shows)
    shows = nil
    vh.task_line(ID)
    if not able() then return done(false, true) end
    asking = vh.talk{name = "Signal", text = "Which one was it?", options = list, seconds = 8, on_answer = function(id, why) asking = nil done(id == "right", id == nil and VOID[why] == true) end}
    if not asking then done(false, true) end
  end)
end
local busy = false
local function run(kind, target)
  local k = KINDS[kind]
  age()
  if busy then return end
  if (k.rank or 1) > rank() then return say("you are not good enough for that yet") end
  if my.battery < k.power then return say("the battery is too low") end
  if kind == "stall" or kind == "alarm" then
    local ok, why = open(target)
    if not ok then return say(why) end
  end
  if kind == "machine" and (my.machines[target.id] or 0) > S.day() then return say("this machine is out of order") end
  busy = true
  my.battery = my.battery - k.power
  save()
  signal(k.digits, function(ok, void)
    busy = false
    -- Until 2026-12-26 a question the game took away counted as the wrong signal: battery gone, a trace, perhaps the police.
    if void or not able() then my.battery = math.min(FULL, my.battery + k.power) save() return end
    if not ok then
      my.trace = math.min(100, my.trace + k.trace + 10)
      save()
      log("%s: the wrong signal, trace %.0f", kind, my.trace)
      say("the wrong signal. That left a trace")
    else
      local did, text = DO[kind](target)
      if not did then my.battery = math.min(FULL, my.battery + k.power) save() return say(text) end
      my.trace = math.min(100, my.trace + k.trace)
      log("%s: done, trace %.0f, battery %.1f", kind, my.trace, my.battery)
      say(text)
      count(kind)
    end
    if cfg.law and my.trace >= HOT and math.random(100) <= my.trace - 40 then followed(KINDS[kind].what) save() end
  end)
end
local function ask()                             -- the key
  if busy or asking or vh.ticks() < quietTill then return end
  quietTill = vh.ticks() + 500
  if S.engaged() == "custody" then return say("your phone is with your things while you are locked up") end
  if not able() then return say("no signal now") end
  age()
  local car, machine = carAhead(), machineHere()
  local options, name = {}, nil
  local function add(kind) local k = KINDS[kind] options[#options + 1] = {id = kind, text = k.what, right = k.power .. " battery"} end
  if machine then name = "Cash machine" add("machine") end
  if car then
    name = name or vh.model_name(vh.model_key(car) or 0) or "Car"
    add("stall") if cfg.alarm then add("alarm") end      -- measured 2026-12-25: SET_VEHICLE_ALARM does nothing in this build
  end
  if rank() >= 4 then add("all") end
  if #options == 0 then return say("nothing in front of you has a signal") end
  asking = vh.talk{name = name or "Around you", text = string.format("Battery %d of %d, trace %d %%", my.battery // 1, FULL, my.trace // 1), options = options, seconds = 12, on_answer = function(id)
    asking = nil
    if KINDS[id] then run(id, id == "machine" and machine or car) end
  end}
end

-- ---------------------------------------------------------------------------------------------------- the page
local page = vh.page("City hack")
page:section("Your phone")
page:status("Rank", function() local r = rank() return string.format("%d of 5, %s%s", r, RANKS[r][2], r < 5 and string.format(", %d more to the next", RANKS[r + 1][1] - my.done) or "") end)
page:status("Battery", function() age() return string.format("%d of %d", my.battery // 1, FULL) end)
page:status("Trace", function() age() return string.format("%d %%, %s", my.trace // 1, my.trace < 30 and "nobody notices" or my.trace < HOT and "somebody wonders" or "they are looking") end)
page:help("From 60 % on each hack may lead the police to you. It fades by 6 % in an hour of the game.")
page:status("Hacks", function() return string.format("%d, $%d from machines", my.done, my.earned) end)
page:action("Look for a signal", ask)
page:help("The same as the key. Close the menu to answer.")
page:key("hack", "Look for a signal", nil, ask)
cfg = page:settings({
  {id = "game", label = "Remember the signal", section = "Settings", default = true, help = "Off: every hack works at once."},
  {id = "alarm", label = "Car alarms (in testing)", default = false, help = "Off: in the game no alarm was heard or seen yet when a mod asked for one."},
  {id = "law", label = "The trace leads the police to you", default = true},
})
page:info("Nothing of it works in a mission, and cars of a mission are never touched.")

vh.on("player_spawned", function()               -- a load: what had begun before it is over
  if shows then vh.cancel(shows) vh.task_line(ID) end
  if asking then vh.note_close(asking) end
  letAllGo()                                     -- alive again at the same place: the cars are still there, and nobody else lets them go
  busy, asking, shows = false, nil, nil
end)
vh.on_stop(function() letAllGo() save() end)
